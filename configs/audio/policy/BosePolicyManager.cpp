// Copyright (C) 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "BoseAudioPolicy"

#include <AudioPolicyManager.h>
#include <log/log.h>

#include "BosePolicyState.h"
#include "PolicyClient.h"

namespace android::bose {

// Construct before AudioPolicyManager and destroy after it. Its destructor closes outputs
// through mpClientInterface, so a derived-class member would die too early.
class ClientOwner {
   protected:
    explicit ClientOwner(AudioPolicyClientInterface* target)
        : state(std::make_shared<PolicyState>()), client(target, state) {}
    const std::shared_ptr<PolicyState> state;
    PolicyClient client;
};

class PolicyManager final : private ClientOwner, public AudioPolicyManager {
   public:
    PolicyManager(const sp<const AudioPolicyConfig>& config, EngineInstance&& engine,
                  AudioPolicyClientInterface* target)
        : ClientOwner(target), AudioPolicyManager(config, std::move(engine), &client) {}

    void publish() { state->publish(); }

    status_t getOutputForAttr(const audio_attributes_t* attr, audio_io_handle_t* output,
                              audio_session_t session, audio_stream_type_t* stream,
                              const AttributionSourceState& attribution, audio_config_t* config,
                              audio_output_flags_t* flags, DeviceIdVector* selectedDevices,
                              audio_port_handle_t* port,
                              std::vector<audio_io_handle_t>* secondaryOutputs,
                              output_type_t* outputType, bool* spatialized,
                              bool* bitPerfect) override {
        const status_t result = AudioPolicyManager::getOutputForAttr(
            attr, output, session, stream, attribution, config, flags, selectedDevices, port,
            secondaryOutputs, outputType, spatialized, bitPerfect);
        if (result == OK && port != nullptr && output != nullptr) {
            // Never resolve an arbitrary package from a shared UID. This is the attribution
            // received by the real policy request, including the nullable package case.
            state->forget(*port);
            if (attribution.uid >= 0 && attribution.packageName.has_value()) {
                state->remember(*port, *output, attribution.uid, *attribution.packageName);
            }
        }
        return result;
    }

    status_t startOutput(audio_port_handle_t port, float* volume, bool* muted) override {
        const status_t result = AudioPolicyManager::startOutput(port, volume, muted);
        if (result == OK) {
            // startSource can reopen/reroute an output. Read the final descriptor only after
            // success, while APS still owns its normal policy lock.
            const auto output = mOutputs.getOutputForClient(port);
            const auto track = output != nullptr ? output->getClient(port) : nullptr;
            if (track != nullptr) {
                state->started(port, output->mIoHandle, track->uid(), track->stream(),
                               track->flags(), output->mFlags);
            } else {
                state->forget(port);
            }
        } else if (result == DEAD_OBJECT || mOutputs.getOutputForClient(port) == nullptr) {
            state->forget(port);
        }
        return result;
    }

    status_t stopOutput(audio_port_handle_t port) override {
        const status_t result = AudioPolicyManager::stopOutput(port);
        if (result == OK)
            state->stopped(port);
        else if (result == DEAD_OBJECT || mOutputs.getOutputForClient(port) == nullptr) {
            state->forget(port);
        }
        return result;
    }

    bool releaseOutput(audio_port_handle_t port) override {
        // Base may call our stopOutput; forget removes only the remaining admitted refs.
        const bool result = AudioPolicyManager::releaseOutput(port);
        state->forget(port);
        return result;
    }
};

}  // namespace android::bose

// Match AudioPolicyService's current factory, including AIDL/XML configuration and engine
// selection. Export C names: APS aborts if an installed custom library lacks either symbol.
extern "C" android::AudioPolicyInterface* createAudioPolicyManager(
    android::AudioPolicyClientInterface* client) {
    using namespace android;
    bose::PolicyManager* manager;
    media::AudioPolicyConfig halConfig;
    if (client->getAudioPolicyConfig(&halConfig) == OK) {
        auto config = AudioPolicyConfig::loadFromApmAidlConfigWithFallback(halConfig);
        manager = new bose::PolicyManager(
            config,
            loadApmEngineLibraryAndCreateEngine(config->getEngineLibraryNameSuffix(),
                                                halConfig.engineConfig),
            client);
    } else {
        auto config = AudioPolicyConfig::loadFromApmXmlConfigWithFallback();
        manager = new bose::PolicyManager(
            config, loadApmEngineLibraryAndCreateEngine(config->getEngineLibraryNameSuffix()),
            client);
    }
    if (manager->initialize() != NO_ERROR) {
        delete manager;
        return nullptr;
    }
    // Failure to publish the observer does not change the default policy's result.
    manager->publish();
    return manager;
}

extern "C" void destroyAudioPolicyManager(android::AudioPolicyInterface* manager) {
    delete manager;
}
