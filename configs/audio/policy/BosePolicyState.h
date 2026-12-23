// Copyright (C) 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <binder/IBinder.h>
#include <system/audio.h>
#include <utils/String8.h>

#include <memory>
#include <string>
#include <vector>

namespace android::bose {

struct Entry {
    std::string package;
    int32_t refs;
    int32_t profile;
};

struct Snapshot {
    int64_t generation;
    int32_t profile;
    std::vector<Entry> queue;
};

// Holds copies only: Binder/worker threads never access APM descriptors or its lock.
class PolicyState : public std::enable_shared_from_this<PolicyState> {
   public:
    PolicyState();
    ~PolicyState();
    void publish();
    void remember(audio_port_handle_t port, audio_io_handle_t output, uid_t uid,
                  const std::string& package);
    void started(audio_port_handle_t port, audio_io_handle_t output, uid_t uid,
                 audio_stream_type_t stream, audio_output_flags_t clientFlags,
                 audio_output_flags_t outputFlags);
    void stopped(audio_port_handle_t port);
    void forget(audio_port_handle_t port);
    void outputOpened(audio_io_handle_t output, audio_output_flags_t flags);
    void forgetOutput(audio_io_handle_t output);
    void invalidate(const std::vector<audio_port_handle_t>& ports);
    void observeParameters(const String8& parameters);
    bool isReady() const;
    Snapshot snapshot() const;
    status_t registerListener(const sp<IBinder>& listener);
    void unregisterListener(const sp<IBinder>& listener);
    void listenerDied(const wp<IBinder>& listener);
    status_t setSpatialMode(audio_io_handle_t output, int32_t mode);

   private:
    struct Impl;
    std::unique_ptr<Impl> mImpl;
};

}  // namespace android::bose
