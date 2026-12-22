/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package com.nullcode.misound.xiaomi

import android.content.ContentResolver
import android.media.AudioManager
import android.os.UserHandle
import android.provider.Settings
import org.json.JSONArray
import org.json.JSONObject

/** Optional built-in speaker EQ overrides for three media-volume ranges. */
internal object VolumeEqProfiles {
    const val ENABLED = "misound_eq_volume_profiles_enabled"
    private const val PREFIX = "misound_eq_volume_profile_"
    const val COUNT = 3

    data class Profile(val preamp: Float, val gains: FloatArray)

    private fun key(slot: Int, speaker: Int): String {
        require(slot in 0 until COUNT && speaker in 0..2)
        return "${PREFIX}${slot}_${speaker}"
    }

    fun enabled(resolver: ContentResolver): Boolean =
        Settings.System.getIntForUser(resolver, ENABLED, 0, UserHandle.USER_CURRENT) == 1

    fun setEnabled(resolver: ContentResolver, enabled: Boolean) {
        Settings.System.putIntForUser(resolver, ENABLED, if (enabled) 1 else 0, UserHandle.USER_CURRENT)
    }

    /** Normalize against the current stream maximum so devices with different steps work. */
    fun slot(current: Int, max: Int): Int {
        if (max <= 0) return 0
        return when {
            current.toLong() * 3 <= max -> 0
            current.toLong() * 3 <= max.toLong() * 2 -> 1
            else -> 2
        }
    }

    fun currentSlot(audio: AudioManager): Int = try {
        if (audio.isStreamMute(AudioManager.STREAM_MUSIC)) 0 else slot(
            audio.getStreamVolume(AudioManager.STREAM_MUSIC),
            audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC),
        )
    } catch (_: RuntimeException) {
        0
    }

    fun read(resolver: ContentResolver, slot: Int, speaker: Int): Profile? {
        val raw = Settings.System.getStringForUser(resolver, key(slot, speaker), UserHandle.USER_CURRENT)
            ?: return null
        return try {
            val obj = JSONObject(raw)
            val preamp = obj.getDouble("preamp").toFloat()
            val array = obj.getJSONArray("gains")
            if (!preamp.isFinite() || array.length() !in EqBands.MIN_COUNT..EqBands.MAX_COUNT) return null
            val gains = FloatArray(array.length()) {
                array.getDouble(it).toFloat().also { gain -> require(gain.isFinite()) }
                    .coerceIn(EqBands.MIN_DB, EqBands.MAX_DB)
            }
            Profile(preamp.coerceIn(EqBands.PRE_MIN_DB, EqBands.PRE_MAX_DB), gains)
        } catch (_: Exception) {
            null
        }
    }

    fun write(resolver: ContentResolver, slot: Int, speaker: Int, preamp: Float, gains: FloatArray) {
        require(gains.size in EqBands.MIN_COUNT..EqBands.MAX_COUNT && preamp.isFinite())
        val array = JSONArray()
        gains.forEach { require(it.isFinite()); array.put(it.toDouble()) }
        val value = JSONObject().put("preamp", preamp.toDouble()).put("gains", array)
        Settings.System.putStringForUser(resolver, key(slot, speaker), value.toString(), UserHandle.USER_CURRENT)
    }

    fun clear(resolver: ContentResolver, slot: Int) {
        for (speaker in 0..2) {
            Settings.System.putStringForUser(resolver, key(slot, speaker), null, UserHandle.USER_CURRENT)
        }
    }

    fun observedKeys(): List<String> = (0 until COUNT).flatMap { slot ->
        (0..2).map { speaker -> key(slot, speaker) }
    }

    fun active(resolver: ContentResolver, audio: AudioManager, speaker: Int): Profile? =
        if (enabled(resolver)) read(resolver, currentSlot(audio), speaker) else null
}
