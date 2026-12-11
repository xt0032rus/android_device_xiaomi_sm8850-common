/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package com.xiaomi.settings

import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.pm.PackageManager
import com.xiaomi.settings.esim.EsimSettingsActivity
import com.xiaomi.settings.esim.EsimSlotController
import android.content.Context
import android.content.Intent
import android.util.Log
import com.xiaomi.settings.touch.TouchReportRateService

class BootCompletedReceiver : BroadcastReceiver() {

    override fun onReceive(context: Context, intent: Intent) {
        if (DEBUG) Log.d(TAG, "Received boot completed intent: ${intent.action}")
        when (intent.action) {
            Intent.ACTION_BOOT_COMPLETED -> onBootCompleted(context)
            Intent.ACTION_LOCKED_BOOT_COMPLETED -> onLockedBootCompleted(context)
        }
    }

    private fun onBootCompleted(context: Context) {
        val pm = context.packageManager
        val supported = pm.hasSystemFeature(PackageManager.FEATURE_TELEPHONY_EUICC) &&
            (context.resources
                .getIntArray(com.android.internal.R.array.non_removable_euicc_slots)
                .isNotEmpty() || EsimSlotController(context).getSwitchableSlot() >= 0)
        val component = ComponentName(context, EsimSettingsActivity::class.java)
        val state = if (supported) PackageManager.COMPONENT_ENABLED_STATE_ENABLED
            else PackageManager.COMPONENT_ENABLED_STATE_DISABLED
        if (pm.getComponentEnabledSetting(component) != state) {
            pm.setComponentEnabledSetting(component, state, PackageManager.DONT_KILL_APP)
        }
    }

    private fun onLockedBootCompleted(context: Context) {
        // Touch
        TouchReportRateService.startService(context)
    }

    companion object {
        private const val TAG = "BootReceiver"
        private val DEBUG = Log.isLoggable(TAG, Log.DEBUG)
    }
}
