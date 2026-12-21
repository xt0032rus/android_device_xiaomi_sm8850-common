/*
 * SPDX-License-Identifier: Apache-2.0
 */

package com.xiaomi.settings

import android.content.ComponentName
import android.content.Intent
import android.os.Bundle
import androidx.preference.Preference
import androidx.preference.PreferenceCategory
import androidx.preference.PreferenceFragmentCompat
import com.android.settingslib.collapsingtoolbar.CollapsingToolbarBaseActivity
import com.android.settingslib.collapsingtoolbar.R as SettingsLibR
import com.xiaomi.settings.audio.MiSoundSettingsActivity
import com.xiaomi.settings.battery.ChargingSettingsActivity
import com.xiaomi.settings.touch.TouchSettingsActivity

class DeviceSettingsActivity : CollapsingToolbarBaseActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setTitle(R.string.device_settings_title)
        if (savedInstanceState == null) {
            supportFragmentManager.beginTransaction()
                .replace(SettingsLibR.id.content_frame, DeviceSettingsFragment())
                .commit()
        }
    }
}

class DeviceSettingsFragment : PreferenceFragmentCompat() {
    override fun onCreatePreferences(savedInstanceState: Bundle?, rootKey: String?) {
        preferenceScreen = preferenceManager.createPreferenceScreen(requireContext())
    }

    override fun onResume() {
        super.onResume()
        preferenceScreen.removeAll()
        val display = group(R.string.device_display_group)
        addPage(display, R.string.device_visdisplay_title, R.string.device_d2_summary,
            R.drawable.device_display, requireContext().packageName,
            "com.xiaomi.visdisplay.VisDisplaySettingsActivity")
        addPage(display, R.string.touch_title, R.string.device_touch_summary,
            R.drawable.device_touch, requireContext().packageName, TouchSettingsActivity::class.java.name)

        val sound = group(R.string.device_sound_group)
        addPage(sound, R.string.misound_title, R.string.device_sound_summary,
            R.drawable.device_sound, requireContext().packageName, MiSoundSettingsActivity::class.java.name)
        addPage(sound, R.string.device_viper_title, R.string.device_viper_summary,
            R.drawable.device_viper, "com.llsl.viper4android",
            "com.llsl.viper4android.ui.MainActivity")

        val power = group(R.string.device_power_group)
        addPage(power, R.string.charging_temp_cutoff_title, R.string.device_charge_summary,
            R.drawable.device_charge, requireContext().packageName, ChargingSettingsActivity::class.java.name)
        addPage(power, R.string.device_thermal_title, R.string.device_thermal_summary,
            R.drawable.device_thermal, requireContext().packageName,
            "com.xiaomi.thermalscene.ThermalSettingsActivity")
    }

    private fun group(title: Int): PreferenceCategory =
        PreferenceCategory(requireContext()).apply {
            setTitle(title)
            isIconSpaceReserved = false
            preferenceScreen.addPreference(this)
        }

    private fun addPage(
        group: PreferenceCategory, title: Int, summary: Int, icon: Int,
        packageName: String, className: String,
    ) {
        val intent = Intent().setComponent(ComponentName(packageName, className))
        if (intent.resolveActivity(requireContext().packageManager) == null) return
        group.addPreference(Preference(requireContext()).apply {
            setTitle(title)
            setSummary(summary)
            setIcon(icon)
            isIconSpaceReserved = true
            this.intent = intent
        })
    }
}
