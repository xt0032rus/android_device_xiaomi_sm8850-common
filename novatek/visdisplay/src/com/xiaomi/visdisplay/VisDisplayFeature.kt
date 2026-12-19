/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package com.xiaomi.visdisplay

import android.content.ComponentName
import android.content.Context
import android.content.pm.PackageManager
import android.os.UserHandle

/** The app is included only in products that enable Novatek VisDisplay. */
object VisDisplayFeature {
    fun isSupported(): Boolean =
        UserHandle.myUserId() == 0

    fun configure(context: Context) {
        val state = if (isSupported()) {
            PackageManager.COMPONENT_ENABLED_STATE_ENABLED
        } else {
            PackageManager.COMPONENT_ENABLED_STATE_DISABLED
        }
        val pm = context.packageManager
        for (cls in listOf(
            VisDisplaySettingsActivity::class.java,
            VisDisplayTileService::class.java,
        )) {
            val component = ComponentName(context, cls)
            if (pm.getComponentEnabledSetting(component) != state) {
                pm.setComponentEnabledSetting(component, state, PackageManager.DONT_KILL_APP)
            }
        }
    }
}
