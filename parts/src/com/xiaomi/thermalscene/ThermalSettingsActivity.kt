/*
 * SPDX-License-Identifier: Apache-2.0
 */

package com.xiaomi.thermalscene

import com.xiaomi.settings.R

import android.content.SharedPreferences
import android.os.Bundle
import android.preference.Preference
import android.preference.PreferenceActivity

@Suppress("DEPRECATION")
class ThermalSettingsActivity : PreferenceActivity(), SharedPreferences.OnSharedPreferenceChangeListener {
    private lateinit var status: Preference
    private val state get() = getSharedPreferences("scene_status", MODE_PRIVATE)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        preferenceScreen = preferenceManager.createPreferenceScreen(this).apply {
            addPreference(Preference(this@ThermalSettingsActivity).apply {
                setTitle(R.string.thermal_automatic)
                setSummary(R.string.thermal_automatic_summary)
                isSelectable = false
            })
            status = Preference(this@ThermalSettingsActivity).apply {
                setTitle(R.string.thermal_current_scene)
                isSelectable = false
            }
            addPreference(status)
        }
        updateStatus()
    }

    override fun onResume() {
        super.onResume()
        state.registerOnSharedPreferenceChangeListener(this)
        updateStatus()
    }

    override fun onPause() {
        state.unregisterOnSharedPreferenceChangeListener(this)
        super.onPause()
    }

    override fun onSharedPreferenceChanged(prefs: SharedPreferences?, key: String?) = updateStatus()

    private fun updateStatus() {
        val label = when (state.getString("scene", null)) {
            "NORMAL" -> R.string.scene_normal
            "PHONE" -> R.string.scene_phone
            "NAVIGATION" -> R.string.scene_navigation
            "VIDEO" -> R.string.scene_video
            "VIDEOCHAT" -> R.string.scene_videochat
            "CAMERA" -> R.string.scene_camera
            "MGAME" -> R.string.scene_game
            "CHARGE" -> R.string.scene_charge
            else -> R.string.scene_unknown
        }
        status.setSummary(label)
    }
}
