/* SPDX-License-Identifier: Apache-2.0 */
package com.nullcode.misound.xiaomi

import android.os.Binder
import android.os.IBinder
import android.os.Parcel
import android.os.ServiceManager

/** Small private protocol with the same-build custom audio policy module, not a vendor HAL. */
class BosePolicyClient(private val onChanged: () -> Unit) : AutoCloseable {
    data class Entry(val packageName: String, val references: Int, val profile: Int)
    data class Snapshot(val generation: Long, val profile: Int, val entries: List<Entry>)

    private var remote: IBinder? = null
    private val deathRecipient = IBinder.DeathRecipient { onChanged() }
    private val listener = object : Binder() {
        override fun onTransact(code: Int, data: Parcel, reply: Parcel?, flags: Int): Boolean {
            if (code == IBinder.FIRST_CALL_TRANSACTION) {
                // audioserver's native UID is 1041. Reject arbitrary callers of this callback.
                if (Binder.getCallingUid() != 1041) return false
                data.enforceInterface(LISTENER_DESCRIPTOR)
                onChanged()
                return true
            }
            return super.onTransact(code, data, reply, flags)
        }
    }

    /** Called only on the audio worker, including after a death notification. */
    fun snapshot(): Snapshot {
        val binder = remote?.takeIf { it.isBinderAlive } ?: run {
            close()
            val connected = checkNotNull(ServiceManager.checkService(SERVICE)) {
                "Bose policy bridge is not registered in audioserver"
            }
            connected.linkToDeath(deathRecipient, 0)
            try {
                transact(connected, 2, { writeStrongBinder(listener) }) { Unit }
            } catch (error: Exception) {
                runCatching { connected.unlinkToDeath(deathRecipient, 0) }
                throw error
            }
            remote = connected
            connected
        }
        return transact(binder, 1, {}) {
            val generation = readLong()
            val profile = readInt()
            require(profile in -1..6) { "Invalid Bose policy profile: $profile" }
            val count = readInt()
            require(count in 0..256) { "Invalid Bose policy queue size: $count" }
            val entries = List(count) {
                val name = checkNotNull(readString())
                val references = readInt()
                val entryProfile = readInt()
                require(name.length in 1..512 && references > 0 && entryProfile in 0..6)
                Entry(name, references, entryProfile)
            }
            Snapshot(generation, profile, entries)
        }
    }

    private fun <T> transact(binder: IBinder, code: Int, input: Parcel.() -> Unit,
            output: Parcel.() -> T): T {
        val data = Parcel.obtain()
        val reply = Parcel.obtain()
        try {
            data.writeInterfaceToken(DESCRIPTOR)
            data.input()
            check(binder.transact(code, data, reply, 0)) { "Bose policy transaction $code failed" }
            reply.readException()
            return reply.output()
        } finally {
            reply.recycle()
            data.recycle()
        }
    }

    fun setSpatialMode(output: Int, mode: Int) {
        require(output > 0 && mode in 0..1)
        val binder = checkNotNull(remote?.takeIf { it.isBinderAlive }) {
            "Bose policy bridge is unavailable for spatial output=$output"
        }
        val status = transact(binder, 4, { writeInt(output); writeInt(mode) }) { readInt() }
        check(status == 0) { "spatializer_type=$mode on output=$output failed: status=$status" }
    }

    override fun close() {
        val binder = remote
        remote = null
        if (binder != null) {
            if (binder.isBinderAlive) runCatching {
                transact(binder, 3, { writeStrongBinder(listener) }) { Unit }
            }
            runCatching { binder.unlinkToDeath(deathRecipient, 0) }
        }
    }

    companion object {
        private const val SERVICE = "xiaomi.bose.audio_policy"
        private const val DESCRIPTOR = "com.xiaomi.bose.audio.IBoseAudioPolicy"
        private const val LISTENER_DESCRIPTOR = "com.xiaomi.bose.audio.IBoseAudioPolicyListener"
    }
}
