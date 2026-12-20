/*
 * SPDX-License-Identifier: Apache-2.0
 */

package com.xiaomi.settings

import android.content.ComponentName
import android.content.Intent
import android.os.Bundle
import androidx.preference.Preference
import androidx.preference.PreferenceFragmentCompat
import com.android.settingslib.collapsingtoolbar.CollapsingToolbarBaseActivity
import com.android.settingslib.collapsingtoolbar.R as SettingsLibR
import com.xiaomi.settings.audio.MiSoundSettingsActivity
import com.xiaomi.settings.battery.ChargingSettingsActivity
import com.xiaomi.settings.esim.EsimSettingsActivity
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
        addPage(R.string.device_visdisplay_title, "com.xiaomi.visdisplay",
            "com.xiaomi.visdisplay.VisDisplaySettingsActivity")
        addPage(R.string.misound_title, MiSoundSettingsActivity::class.java.name)
        addPage(R.string.touch_title, TouchSettingsActivity::class.java.name)
        addPage(R.string.charging_temp_cutoff_title, ChargingSettingsActivity::class.java.name)
        addPage(R.string.device_thermal_title, "com.xiaomi.thermalscene",
            "com.xiaomi.thermalscene.ThermalSettingsActivity")
        addPage(R.string.esim_settings_title, EsimSettingsActivity::class.java.name)
    }

    private fun addPage(title: Int, className: String) =
        addPage(title, requireContext().packageName, className)

    private fun addPage(title: Int, packageName: String, className: String) {
        val intent = Intent().setComponent(ComponentName(packageName, className))
        if (intent.resolveActivity(requireContext().packageManager) == null) return
        preferenceScreen.addPreference(Preference(requireContext()).apply {
            this.title = getString(title)
            this.intent = intent
        })
    }
}
