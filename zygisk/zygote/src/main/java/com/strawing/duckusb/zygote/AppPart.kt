package com.strawing.duckusb.zygote

import com.strawing.duckusb.common.Config
import com.strawing.duckusb.zygote.hook.Native
import com.strawing.duckusb.zygote.util.Logx
import com.strawing.duckusb.zygote.util.ModuleConfig
import com.strawing.duckusb.zygote.util.NativeLib

object AppPart {

    fun preSpecialize(packageName: String?) {
        if (packageName == Config.PKG) {
            runCatching { System.setProperty(Config.LIVE_PROPERTY, Config.MODULE_VERSION) }
            return
        }
        armPropSpoof(packageName)
        armSocketSpoof(packageName)
    }

    private fun armPropSpoof(packageName: String?) {
        val config = ModuleConfig.config
        if (ModuleConfig.disabled || config.paused || !config.spoofUsbState) return

        val overrides = LinkedHashMap(Config.PROP_OVERRIDES)
        if (overrides.isEmpty()) return

        if (!NativeLib.load(ModuleConfig.moduleDir)) return

        val armed = runCatching {
            Native.installPropHooks(overrides.keys.toTypedArray(), overrides.values.toTypedArray())
        }.getOrElse {
            Logx.e("property spoof failed to arm for $packageName", it)
            0
        }
        if (armed > 0) Logx.i("property spoof armed for $packageName: $armed keys")
    }

    /**
     * Answers the adbd connection probes the way a genuinely stopped adbd does: the abstract
     * @jdwp-control / @adbd listeners read ECONNREFUSED and the /dev/socket/adbd path reads
     * ENOENT. Detectors resolve these by connect()ing and comparing errno, so the lie has to
     * live in connect itself (Native socket hook, Dobby-patched libc).
     *
     * Mirrors service.sh's mask chain on purpose: hiding the endpoint is only coherent while
     * the property mask claims adbd is stopped, and the boot script removes the node in the
     * same conditions.
     */
    private fun armSocketSpoof(packageName: String?) {
        val config = ModuleConfig.config
        if (ModuleConfig.disabled || config.paused || !config.spoofAdbSockets) return
        if (!config.hookSystemServer || !config.frameworkMode || !config.spoofSettings || !config.spoofProps) return

        if (!NativeLib.load(ModuleConfig.moduleDir)) return

        val armed = runCatching {
            Native.installSocketHooks()
        }.getOrElse {
            Logx.e("adb socket spoof failed to arm for $packageName", it)
            0
        }
        if (armed > 0) Logx.i("adb socket spoof armed for $packageName")
    }
}
