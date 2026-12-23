// Copyright (C) 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "BoseAudioPolicy"

#include "BosePolicyState.h"

#include <binder/Binder.h>
#include <binder/IPCThreadState.h>
#include <binder/IServiceManager.h>
#include <binder/Parcel.h>
#include <json/json.h>
#include <log/log.h>
#include <media/AudioParameter.h>
#include <media/AudioSystem.h>
#include <pthread.h>
#include <tinyxml2.h>
#include <utils/String16.h>

#include <algorithm>
#include <condition_variable>
#include <fstream>
#include <limits>
#include <list>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace android::bose {
namespace {
constexpr size_t kMaxPackages = 256;
constexpr uid_t kSystemUid = 1000;
constexpr char kServiceName[] = "xiaomi.bose.audio_policy";
constexpr const char* const kConfigCandidatePaths[] = {
    "/odm/etc/audio/audio_effects_config.json",
};
constexpr const char* const kRegistryCandidatePaths[] = {
    "/odm/etc/audio/audio_app_registry.xml",
};

bool validPackage(const std::string& name) {
    return !name.empty() && name.size() <= 255 &&
           std::all_of(name.begin(), name.end(), [](unsigned char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '_' || c == '.';
           });
}

class PolicyService final : public BBinder {
   public:
    explicit PolicyService(std::weak_ptr<PolicyState> state) : mState(std::move(state)) {}
    const String16& getInterfaceDescriptor() const override {
        static const String16 descriptor("com.xiaomi.bose.audio.IBoseAudioPolicy");
        return descriptor;
    }

   protected:
    status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags) override {
        if (code < FIRST_CALL_TRANSACTION || code > FIRST_CALL_TRANSACTION + 3) {
            return BBinder::onTransact(code, data, reply, flags);
        }
        if (IPCThreadState::self()->getCallingUid() != kSystemUid ||
            !data.enforceInterface(getInterfaceDescriptor()))
            return PERMISSION_DENIED;
        if (reply == nullptr || (flags & FLAG_ONEWAY)) return BAD_VALUE;
        const auto state = mState.lock();
        if (!state) return DEAD_OBJECT;
        if (code == FIRST_CALL_TRANSACTION) {
            if (data.dataAvail() != 0) return BAD_VALUE;
            if (!state->isReady()) return NO_INIT;
            const Snapshot snapshot = state->snapshot();
            if (snapshot.queue.size() > kMaxPackages) return BAD_VALUE;
            reply->writeInt32(0);  // Parcel.readException() / no exception.
            reply->writeInt64(snapshot.generation);
            reply->writeInt32(snapshot.profile);
            reply->writeInt32(static_cast<int32_t>(snapshot.queue.size()));
            for (const auto& entry : snapshot.queue) {
                reply->writeString16(String16(entry.package.c_str()));
                reply->writeInt32(entry.refs);
                reply->writeInt32(entry.profile);
            }
        } else if (code == FIRST_CALL_TRANSACTION + 3) {
            int32_t output, mode;
            if (data.readInt32(&output) != OK || data.readInt32(&mode) != OK ||
                data.dataAvail() != 0)
                return BAD_VALUE;
            const status_t status = state->setSpatialMode(output, mode);
            reply->writeInt32(0);
            reply->writeInt32(status);
        } else {
            sp<IBinder> listener;
            if (data.readStrongBinder(&listener) != OK || listener == nullptr ||
                data.dataAvail() != 0)
                return BAD_VALUE;
            if (code == FIRST_CALL_TRANSACTION + 1) {
                const status_t status = state->registerListener(listener);
                if (status != OK) return status;
            } else {
                state->unregisterListener(listener);
            }
            reply->writeInt32(0);
        }
        return reply->errorCheck();
    }

   private:
    const std::weak_ptr<PolicyState> mState;
};

class ListenerDeath final : public IBinder::DeathRecipient {
   public:
    explicit ListenerDeath(std::weak_ptr<PolicyState> state) : mState(std::move(state)) {}
    void binderDied(const wp<IBinder>& who) override {
        if (const auto state = mState.lock()) state->listenerDied(who);
    }

   private:
    const std::weak_ptr<PolicyState> mState;
};
}  // namespace

struct PolicyState::Impl {
    struct Port {
        audio_io_handle_t output;
        uid_t uid;
        std::string package;
        int32_t admitted = 0;
    };
    struct Listener {
        sp<IBinder> binder;
        sp<ListenerDeath> death;
    };
    mutable std::mutex mutex;
    std::condition_variable condition;
    pthread_t worker{};
    bool workerStarted = false;
    bool stopping = false;
    bool pending = false;
    bool ready = false;
    // Stock create() clears this field. Only the exact GameAudioEnhancer command turns it on.
    bool gameSoundMode = false;
    int64_t generation = 0;
    int32_t currentProfile = -1;
    std::list<Entry> queue;
    std::unordered_map<audio_port_handle_t, Port> ports;
    std::unordered_set<audio_io_handle_t> spatialOutputs;
    std::unordered_map<std::string, int32_t> profiles;
    std::unordered_set<std::string> voiceAssist, smallGame, ctsAudio, lowPowerGame;
    std::vector<Listener> listeners;

    void changed() {
        ++generation;
        // Native updateUserScenario leaves the effect's previous scenario when the FIFO empties.
        // Preserve it here too, including a complete start/stop burst coalesced into one callback.
        if (!queue.empty()) currentProfile = queue.front().profile;
        pending = true;
        condition.notify_one();
    }

    auto findPackage(const std::string& package) {
        return std::find_if(queue.begin(), queue.end(),
                            [&](const Entry& entry) { return entry.package == package; });
    }

    void removeRefs(Port& port, int32_t refs) {
        refs = std::min(refs, port.admitted);
        if (refs <= 0) return;
        port.admitted -= refs;
        auto entry = findPackage(port.package);
        if (entry != queue.end()) {
            entry->refs -= refs;
            if (entry->refs <= 0) queue.erase(entry);
            changed();
        }
    }

    bool loadConfig() {
        bool configFound = false;
        for (const char* path : kConfigCandidatePaths) {
            std::ifstream input(path);
            if (!input.is_open()) continue;

            Json::CharReaderBuilder builder;
            builder["rejectDupKeys"] = true;
            Json::Value config;
            std::string error;
            if (!Json::parseFromStream(builder, input, &config, &error) ||
                !config.isObject() || !config["app_profiles"].isObject()) {
                ALOGW("Failed to parse audio effects config at %s: %s", path, error.c_str());
                continue;
            }

            size_t count = 0;
            for (const auto& category : config["app_profiles"]) {
                if (!category.isObject() || !category["dolby_profile"].isInt() ||
                    !category["packages"].isArray()) {
                    continue;
                }
                const int profile = category["dolby_profile"].asInt();
                if (profile < 0 || profile > 6) continue;
                for (const auto& package : category["packages"]) {
                    if (package.isString() && validPackage(package.asString())) {
                        if (profiles.emplace(package.asString(), profile).second) {
                            ++count;
                        }
                    }
                }
            }
            ALOGI("Loaded %zu scenario packages from %s", count, path);
            configFound = true;
            break;
        }

        if (!configFound) {
            ALOGW("No audio_effects_config.json found across candidate paths; app profiles will be empty");
        }

        bool registryFound = false;
        for (const char* path : kRegistryCandidatePaths) {
            tinyxml2::XMLDocument registry;
            if (registry.LoadFile(path) != tinyxml2::XML_SUCCESS) continue;

            const auto* root = registry.FirstChildElement("AudioAppRegistry");
            if (root == nullptr) continue;

            for (auto* category = root->FirstChildElement("Category"); category != nullptr;
                 category = category->NextSiblingElement("Category")) {
                const char* name = category->Attribute("name");
                if (name == nullptr) continue;
                std::unordered_set<std::string>* destination = nullptr;
                const std::string categoryName(name);
                if (categoryName == "voice_assist")
                    destination = &voiceAssist;
                else if (categoryName == "small_game")
                    destination = &smallGame;
                else if (categoryName == "cts_audio")
                    destination = &ctsAudio;
                else if (categoryName == "low_power_game")
                    destination = &lowPowerGame;
                if (destination == nullptr) continue;
                for (auto* app = category->FirstChildElement("App"); app != nullptr;
                     app = app->NextSiblingElement("App")) {
                    const char* package = app->Attribute("package");
                    if (package != nullptr && validPackage(package)) destination->emplace(package);
                }
            }
            ALOGI("Loaded audio app registry from %s", path);
            registryFound = true;
            break;
        }

        if (!registryFound) {
            ALOGW("No audio_app_registry.xml found across candidate paths; category filters will be empty");
        }

        ALOGI("Audio policy initialization complete (profiles=%zu, voiceAssist=%zu, smallGame=%zu, cts=%zu, lowPower=%zu)",
              profiles.size(), voiceAssist.size(), smallGame.size(), ctsAudio.size(), lowPowerGame.size());
        return true;
    }
};

PolicyState::PolicyState() : mImpl(std::make_unique<Impl>()) {
    mImpl->ready = mImpl->loadConfig();
    if (!mImpl->ready)
        ALOGW("Invalid Bose scenario configuration; default audio policy is unchanged");
}

PolicyState::~PolicyState() {
    std::vector<Impl::Listener> listeners;
    {
        std::lock_guard lock(mImpl->mutex);
        mImpl->stopping = true;
        listeners.swap(mImpl->listeners);
        mImpl->condition.notify_one();
    }
    if (mImpl->workerStarted) pthread_join(mImpl->worker, nullptr);
    for (const auto& listener : listeners) listener.binder->unlinkToDeath(listener.death);
}

void PolicyState::publish() {
    // This thread is the only notification producer. Neither service-manager calls nor listener
    // transactions run on APS's policy thread, and it never dereferences mOutputs/clients.
    const auto run = +[](void* context) -> void* {
        auto* state = static_cast<PolicyState*>(context);
        auto& impl = *state->mImpl;
        pthread_setname_np(pthread_self(), "BosePolicy");
        const sp<PolicyService> service = sp<PolicyService>::make(state->weak_from_this());
        const auto manager = defaultServiceManager();
        const status_t status =
            manager != nullptr ? manager->addService(String16(kServiceName), service) : NO_INIT;
        if (status != OK) ALOGW("Scenario Binder registration failed: %d", status);
        for (;;) {
            std::vector<Impl::Listener> listeners;
            {
                std::unique_lock lock(impl.mutex);
                impl.condition.wait(lock, [&] { return impl.stopping || impl.pending; });
                if (impl.stopping) break;
                impl.pending = false;
                listeners = impl.listeners;
            }
            for (const auto& listener : listeners) {
                Parcel data;
                data.writeInterfaceToken(
                    String16("com.xiaomi.bose.audio.IBoseAudioPolicyListener"));
                const status_t result = listener.binder->transact(
                    IBinder::FIRST_CALL_TRANSACTION, data, nullptr, IBinder::FLAG_ONEWAY);
                if (result != OK) {
                    listener.binder->unlinkToDeath(listener.death);
                    state->listenerDied(listener.binder);
                }
            }
        }
        return nullptr;
    };
    const int result = pthread_create(&mImpl->worker, nullptr, run, this);
    mImpl->workerStarted = result == 0;
    if (result != 0) ALOGW("Scenario notification thread unavailable: %d", result);
}

void PolicyState::remember(audio_port_handle_t port, audio_io_handle_t output, uid_t uid,
                           const std::string& package) {
    if (!validPackage(package) || port == AUDIO_PORT_HANDLE_NONE) return;
    std::lock_guard lock(mImpl->mutex);
    if (!mImpl->ready) return;
    mImpl->ports.insert_or_assign(port, Impl::Port{output, uid, package, 0});
}

void PolicyState::started(audio_port_handle_t port, audio_io_handle_t output, uid_t uid,
                          audio_stream_type_t stream, audio_output_flags_t clientFlags,
                          audio_output_flags_t outputFlags) {
    std::lock_guard lock(mImpl->mutex);
    auto found = mImpl->ports.find(port);
    if (found == mImpl->ports.end()) return;
    auto& track = found->second;
    if (track.uid != uid) {
        mImpl->removeRefs(track, track.admitted);
        mImpl->ports.erase(found);
        return;
    }
    if (track.output != output) {
        // A port rerouted to another output must not leave refs on the previous output.
        mImpl->removeRefs(track, track.admitted);
        track.output = output;
    }
    const auto& package = track.package;
    if (uid == kSystemUid || mImpl->voiceAssist.count(package) || mImpl->smallGame.count(package))
        return;
    const bool gameOverride = mImpl->gameSoundMode && mImpl->lowPowerGame.count(package);
    if (!gameOverride && !mImpl->ctsAudio.count(package) && stream != AUDIO_STREAM_VOICE_CALL &&
        ((clientFlags | outputFlags) & AUDIO_OUTPUT_FLAG_FAST))
        return;
    auto entry = mImpl->findPackage(package);
    if (track.admitted == std::numeric_limits<int32_t>::max() ||
        (entry != mImpl->queue.end() && entry->refs == std::numeric_limits<int32_t>::max())) {
        ALOGW("Rejecting scenario refcount overflow");
        return;
    }
    if (entry == mImpl->queue.end()) {
        if (mImpl->queue.size() >= kMaxPackages) {
            ALOGW("Rejecting scenario queue overflow");
            return;
        }
        const auto profile = mImpl->profiles.find(package);
        mImpl->queue.push_back(
            {package, 1, profile == mImpl->profiles.end() ? 1 : profile->second});
    } else {
        ++entry->refs;  // Duplicate starts retain the first-active FIFO position.
    }
    ++track.admitted;
    mImpl->changed();
}

void PolicyState::stopped(audio_port_handle_t port) {
    std::lock_guard lock(mImpl->mutex);
    const auto found = mImpl->ports.find(port);
    // Balance the exact admission at start, even if game mode/flags changed since then.
    if (found != mImpl->ports.end()) mImpl->removeRefs(found->second, 1);
}

void PolicyState::forget(audio_port_handle_t port) {
    std::lock_guard lock(mImpl->mutex);
    const auto found = mImpl->ports.find(port);
    if (found == mImpl->ports.end()) return;
    mImpl->removeRefs(found->second, found->second.admitted);
    mImpl->ports.erase(found);
}

void PolicyState::outputOpened(audio_io_handle_t output, audio_output_flags_t flags) {
    if (output <= AUDIO_IO_HANDLE_NONE) return;
    std::lock_guard lock(mImpl->mutex);
    if ((flags & AUDIO_OUTPUT_FLAG_SPATIALIZER) != 0) {
        if (mImpl->spatialOutputs.insert(output).second) mImpl->changed();
    } else if (mImpl->spatialOutputs.erase(output) != 0) {
        mImpl->changed();
    }
}

void PolicyState::forgetOutput(audio_io_handle_t output) {
    std::lock_guard lock(mImpl->mutex);
    if (mImpl->spatialOutputs.erase(output) != 0) mImpl->changed();
    for (auto it = mImpl->ports.begin(); it != mImpl->ports.end();) {
        if (it->second.output == output) {
            mImpl->removeRefs(it->second, it->second.admitted);
            it = mImpl->ports.erase(it);
        } else
            ++it;
    }
}

void PolicyState::invalidate(const std::vector<audio_port_handle_t>& ports) {
    std::lock_guard lock(mImpl->mutex);
    for (const auto port : ports) {
        const auto found = mImpl->ports.find(port);
        if (found != mImpl->ports.end()) {
            mImpl->removeRefs(found->second, found->second.admitted);
        }
    }
}

void PolicyState::observeParameters(const String8& parameters) {
    AudioParameter values(parameters);
    String8 mode;
    if (values.get(String8("audio_game_sound_mode_switch"), mode) != OK) return;
    std::lock_guard lock(mImpl->mutex);
    // Stock GameAudioEnhancer sends sendparam=AudioGameEnhance;...=on/off to AudioSystem.
    // We observe only commands actually passing through this policy client. AOSP has no
    // GameTurbo producer/inbound Xiaomi extension here; do not invent a property/default-on.
    mImpl->gameSoundMode = mode == String8("on");
}

bool PolicyState::isReady() const {
    // Immutable after construction, before either worker publication or Binder exposure.
    return mImpl->ready;
}

Snapshot PolicyState::snapshot() const {
    std::lock_guard lock(mImpl->mutex);
    return {mImpl->generation, mImpl->currentProfile, {mImpl->queue.begin(), mImpl->queue.end()}};
}

status_t PolicyState::registerListener(const sp<IBinder>& listener) {
    {
        std::lock_guard lock(mImpl->mutex);
        if (mImpl->stopping) return DEAD_OBJECT;
        for (const auto& old : mImpl->listeners)
            if (old.binder == listener) return OK;
    }
    const auto death = sp<ListenerDeath>::make(weak_from_this());
    const status_t result = listener->linkToDeath(death);
    if (result != OK) return result;
    std::vector<Impl::Listener> oldListeners;
    bool accepted = false;
    {
        std::lock_guard lock(mImpl->mutex);
        if (!mImpl->stopping) {
            // One system controller. A recreated Service replaces its predecessor even when
            // the persistent app process (and its old Binder) is still alive.
            oldListeners.swap(mImpl->listeners);
            mImpl->listeners.push_back({listener, death});
            mImpl->pending = true;
            mImpl->condition.notify_one();
            accepted = true;
        }
    }
    for (const auto& old : oldListeners) old.binder->unlinkToDeath(old.death);
    if (accepted) return OK;
    listener->unlinkToDeath(death);
    return DEAD_OBJECT;
}

void PolicyState::unregisterListener(const sp<IBinder>& listener) {
    std::vector<Impl::Listener> removed;
    {
        std::lock_guard lock(mImpl->mutex);
        if (!mImpl->listeners.empty() && mImpl->listeners.front().binder == listener) {
            removed.swap(mImpl->listeners);
        }
    }
    for (const auto& old : removed) old.binder->unlinkToDeath(old.death);
}

void PolicyState::listenerDied(const wp<IBinder>& listener) {
    std::lock_guard lock(mImpl->mutex);
    auto& listeners = mImpl->listeners;
    listeners.erase(
        std::remove_if(listeners.begin(), listeners.end(),
                       [&](const auto& old) { return wp<IBinder>(old.binder) == listener; }),
        listeners.end());
}

status_t PolicyState::setSpatialMode(audio_io_handle_t output, int32_t mode) {
    if (output <= AUDIO_IO_HANDLE_NONE || (mode != 0 && mode != 1)) return BAD_VALUE;
    {
        std::lock_guard lock(mImpl->mutex);
        if (mImpl->stopping || mImpl->spatialOutputs.count(output) == 0) return BAD_VALUE;
    }
    // This runs only on a Binder thread, with neither the observer mutex nor APS's policy lock.
    // The output may close concurrently; return AudioFlinger's status so the controller retries
    // with Spatializer.getOutput(). Never fall back to the global (zero) I/O handle.
    return AudioSystem::setParameters(
        output, String8(("spatializer_type=" + std::to_string(mode)).c_str()));
}

}  // namespace android::bose
