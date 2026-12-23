// Copyright (C) 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <AudioPolicyInterface.h>

#include "BosePolicyState.h"

namespace android::bose {

// Exact forwarding surface of this Android branch. override keeps API drift visible.
class PolicyClient final : public AudioPolicyClientInterface {
   public:
    PolicyClient(AudioPolicyClientInterface* target, std::shared_ptr<PolicyState> state)
        : mTarget(target), mState(std::move(state)) {}

    status_t getAudioPolicyConfig(media::AudioPolicyConfig* config) override {
        return mTarget->getAudioPolicyConfig(config);
    }

    audio_module_handle_t loadHwModule(const char* name) override {
        return mTarget->loadHwModule(name);
    }

    status_t openOutput(audio_module_handle_t module, audio_io_handle_t* output,
                        audio_config_t* halConfig, audio_config_base_t* mixerConfig,
                        const sp<DeviceDescriptorBase>& device, uint32_t* latencyMs,
                        audio_output_flags_t* flags, audio_attributes_t audioAttributes,
                        int32_t mixPortHalId) override {
        const status_t status =
            mTarget->openOutput(module, output, halConfig, mixerConfig, device, latencyMs, flags,
                                audioAttributes, mixPortHalId);
        if (status == OK && output != nullptr && flags != nullptr) {
            mState->outputOpened(*output, *flags);
        }
        return status;
    }

    audio_io_handle_t openDuplicateOutput(audio_io_handle_t output1,
                                          audio_io_handle_t output2) override {
        return mTarget->openDuplicateOutput(output1, output2);
    }

    status_t closeOutput(audio_io_handle_t output) override {
        const status_t status = mTarget->closeOutput(output);
        // APM removes the descriptor even if the HAL close reports an error.
        mState->forgetOutput(output);
        return status;
    }

    status_t suspendOutput(audio_io_handle_t output) override {
        return mTarget->suspendOutput(output);
    }

    status_t restoreOutput(audio_io_handle_t output) override {
        return mTarget->restoreOutput(output);
    }

    status_t openInput(audio_module_handle_t module, audio_io_handle_t* input,
                       audio_config_t* config, audio_devices_t* device, const String8& address,
                       audio_source_t source, audio_input_flags_t flags,
                       int32_t mixPortHalId) override {
        return mTarget->openInput(module, input, config, device, address, source, flags,
                                  mixPortHalId);
    }

    status_t closeInput(audio_io_handle_t input) override { return mTarget->closeInput(input); }

    status_t setPortsVolume(const std::vector<audio_port_handle_t>& ports, float volume, bool muted,
                            audio_io_handle_t output, int delayMs) override {
        return mTarget->setPortsVolume(ports, volume, muted, output, delayMs);
    }

    void setParameters(audio_io_handle_t ioHandle, const String8& keyValuePairs,
                       int delayMs) override {
        mTarget->setParameters(ioHandle, keyValuePairs, delayMs);
        mState->observeParameters(keyValuePairs);
    }

    String8 getParameters(audio_io_handle_t ioHandle, const String8& keys) override {
        return mTarget->getParameters(ioHandle, keys);
    }

    status_t setVoiceVolume(float volume, int delayMs) override {
        return mTarget->setVoiceVolume(volume, delayMs);
    }

    status_t moveEffects(audio_session_t session, audio_io_handle_t srcOutput,
                         audio_io_handle_t dstOutput) override {
        return mTarget->moveEffects(session, srcOutput, dstOutput);
    }

    void setEffectSuspended(int effectId, audio_session_t sessionId, bool suspended) override {
        mTarget->setEffectSuspended(effectId, sessionId, suspended);
    }

    status_t createAudioPatch(const struct audio_patch* patch, audio_patch_handle_t* handle,
                              int delayMs) override {
        return mTarget->createAudioPatch(patch, handle, delayMs);
    }

    status_t releaseAudioPatch(audio_patch_handle_t handle, int delayMs) override {
        return mTarget->releaseAudioPatch(handle, delayMs);
    }

    status_t setAudioPortConfig(const struct audio_port_config* config, int delayMs) override {
        return mTarget->setAudioPortConfig(config, delayMs);
    }

    void onAudioPortListUpdate() override {
        mTarget->onAudioPortListUpdate();
    }

    void onAudioPatchListUpdate() override { mTarget->onAudioPatchListUpdate(); }

    void onAudioVolumeGroupChanged(volume_group_t group, int flags) override {
        mTarget->onAudioVolumeGroupChanged(group, flags);
    }

    audio_unique_id_t newAudioUniqueId(audio_unique_id_use_t use) override {
        return mTarget->newAudioUniqueId(use);
    }

    void onDynamicPolicyMixStateUpdate(String8 regId, int32_t state) override {
        mTarget->onDynamicPolicyMixStateUpdate(regId, state);
    }

    void onRecordingConfigurationUpdate(int event, const record_client_info_t* clientInfo,
                                        const audio_config_base_t* clientConfig,
                                        std::vector<effect_descriptor_t> clientEffects,
                                        const audio_config_base_t* deviceConfig,
                                        std::vector<effect_descriptor_t> effects,
                                        audio_patch_handle_t patchHandle,
                                        audio_source_t source) override {
        mTarget->onRecordingConfigurationUpdate(event, clientInfo, clientConfig, clientEffects,
                                                deviceConfig, effects, patchHandle, source);
    }

    void onRoutingUpdated() override { mTarget->onRoutingUpdated(); }

    void onVolumeRangeInitRequest() override { mTarget->onVolumeRangeInitRequest(); }

    void setSoundTriggerCaptureState(bool active) override {
        mTarget->setSoundTriggerCaptureState(active);
    }

    status_t getAudioPort(struct audio_port_v7* port) override {
        return mTarget->getAudioPort(port);
    }

    status_t updateSecondaryOutputs(
        const TrackSecondaryOutputsMap& trackSecondaryOutputs) override {
        return mTarget->updateSecondaryOutputs(trackSecondaryOutputs);
    }

    status_t setDeviceConnectedState(const struct audio_port_v7* port,
                                     media::DeviceConnectedState state) override {
        return mTarget->setDeviceConnectedState(port, state);
    }

    status_t invalidateTracks(const std::vector<audio_port_handle_t>& portIds) override {
        const status_t status = mTarget->invalidateTracks(portIds);
        if (status == OK) mState->invalidate(portIds);
        return status;
    }

    status_t getAudioMixPort(const struct audio_port_v7* devicePort, struct audio_port_v7* mixPort,
                             int32_t mixPortHalId) override {
        return mTarget->getAudioMixPort(devicePort, mixPort, mixPortHalId);
    }

    status_t setTracksInternalMute(
        const std::vector<media::TrackInternalMuteInfo>& tracksInternalMute) override {
        return mTarget->setTracksInternalMute(tracksInternalMute);
    }

    status_t getMmapPolicyInfos(
        media::audio::common::AudioMMapPolicyType policyType,
        std::vector<media::audio::common::AudioMMapPolicyInfo>* policyInfos) override {
        return mTarget->getMmapPolicyInfos(policyType, policyInfos);
    }

    error::BinderResult<bool> checkPermissionForInput(const AttributionSourceState& attr,
                                                      const PermissionReqs& req) override {
        return mTarget->checkPermissionForInput(attr, req);
    }

    status_t getFlushFromFrameSupport(
        audio_module_handle_t module, const media::audio::common::AudioPortConfig& config,
        media::audio::common::FlushFromFrameSupport* support) const override {
        return mTarget->getFlushFromFrameSupport(module, config, support);
    }

   private:
    AudioPolicyClientInterface* const mTarget;
    const std::shared_ptr<PolicyState> mState;
};

}  // namespace android::bose
