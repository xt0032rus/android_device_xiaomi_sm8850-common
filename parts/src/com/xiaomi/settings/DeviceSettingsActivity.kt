/*
 * SPDX-License-Identifier: Apache-2.0
 */

package com.xiaomi.settings

import android.content.ActivityNotFoundException
import android.content.ComponentName
import android.content.Intent
import android.os.Bundle
import android.util.Log
import androidx.preference.Preference
import androidx.preference.PreferenceCategory
import androidx.preference.PreferenceFragmentCompat
import com.android.settingslib.collapsingtoolbar.CollapsingToolbarBaseActivity
import com.android.settingslib.collapsingtoolbar.R as SettingsLibR
import com.xiaomi.settings.audio.MiSoundSettingsActivity
import com.xiaomi.settings.battery.ChargingSettingsActivity
import com.xiaomi.settings.touch.TouchSettingsActivity
import com.xiaomi.thermalscene.ThermalSettingsActivity
import com.xiaomi.visdisplay.VisDisplaySettingsActivity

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
            VisDisplaySettingsActivity::class.java.name)
        addPage(display, R.string.touch_title, R.string.device_touch_summary,
            R.drawable.device_touch, requireContext().packageName, TouchSettingsActivity::class.java.name)

        val sound = group(R.string.device_sound_group)
        addPage(sound, R.string.misound_title, R.string.device_sound_summary,
            R.drawable.device_sound, requireContext().packageName, MiSoundSettingsActivity::class.java.name)
        addPage(sound, R.string.device_viper_title, R.string.device_viper_summary,
            R.drawable.device_viper, "com.llsl.viper4android",
            "com.llsl.viper4android.ui.MainActivity")
        addPage(sound, R.string.device_dolby_title, R.string.device_dolby_summary,
            R.drawable.device_sound, "org.lunaris.dolby", "org.lunaris.dolby.ui.DolbyActivity")

        val power = group(R.string.device_power_group)
        addPage(power, R.string.charging_temp_cutoff_title, R.string.device_charge_summary,
            R.drawable.device_charge, requireContext().packageName, ChargingSettingsActivity::class.java.name)
        addPage(power, R.string.device_thermal_title, R.string.device_thermal_summary,
            R.drawable.device_thermal, requireContext().packageName,
            ThermalSettingsActivity::class.java.name)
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
        val context = requireContext()
        if (context.packageManager.resolveActivity(intent, 0) == null) return
        group.addPreference(Preference(requireContext()).apply {
            setTitle(title)
            setSummary(summary)
            setIcon(icon)
            isIconSpaceReserved = true
            setOnPreferenceClickListener {
                try {
                    context.startActivity(intent)
                } catch (e: ActivityNotFoundException) {
                    Log.w("DeviceSettings", "Activity unavailable: ${intent.component}", e)
                } catch (e: SecurityException) {
                    Log.w("DeviceSettings", "Activity access denied: ${intent.component}", e)
                }
                true
            }
        })
    }
}
