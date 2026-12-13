MODDIR=${0%/*}
COUNT_FILE="$MODDIR/boot_attempts"
MAX=3

COUNT=0
[ -f "$COUNT_FILE" ] && COUNT=$(cat "$COUNT_FILE" 2>/dev/null)
case "$COUNT" in
    ''|*[!0-9]*) COUNT=0 ;;
esac

COUNT=$((COUNT + 1))
echo "$COUNT" > "$COUNT_FILE"
chmod 0644 "$COUNT_FILE"

if [ "$COUNT" -ge "$MAX" ]; then
    touch "$MODDIR/disable_hooks"
    chmod 0644 "$MODDIR/disable_hooks"
    log -t DuckUSB "boot attempt $COUNT reached the limit, hooks disabled"
fi

# Hold the adbd JDWP control socket name before adbd binds it. adbd starts on `boot`, this
# script runs at post-fs-data, so the bind lands first. adbconnection_listen() logs a bind
# failure and exits its thread, so adb itself keeps working; what changes is that every
# connect() to @jdwp-control reads ECONNREFUSED until the next boot, which is exactly what a
# device with adbd stopped looks like to connect-probing detectors. Nothing is injected and
# no code page is patched.
squat_wanted() {
    CONFIG="$MODDIR/config.json"
    [ -f "$MODDIR/disable_hooks" ] && return 1
    [ -f "$CONFIG" ] || return 1
    grep -q '"paused"[[:space:]]*:[[:space:]]*true' "$CONFIG" && return 1
    # configs from before the switch existed default to on, like the app does
    grep -q '"spoofAdbSockets"[[:space:]]*:[[:space:]]*false' "$CONFIG" && return 1
    for key in spoofProps hookSystemServer frameworkMode spoofSettings; do
        grep -q "\"$key\"[[:space:]]*:[[:space:]]*true" "$CONFIG" || return 1
    done
    return 0
}

if squat_wanted; then
    case "$(getprop ro.product.cpu.abi)" in
        arm64*) SQUAT="$MODDIR/bin/arm64-v8a/jdwp-squat" ;;
        *) SQUAT="$MODDIR/bin/armeabi-v7a/jdwp-squat" ;;
    esac
    if [ -f "$SQUAT" ]; then
        chmod 0755 "$SQUAT"
        setsid "$SQUAT" --hold >/dev/null 2>&1 &
        sleep 1
        if pidof jdwp-squat >/dev/null 2>&1; then
            log -t DuckUSB "jdwp-control name held before adbd could bind it"
        else
            log -t DuckUSB "jdwp squat did not start"
        fi
    else
        log -t DuckUSB "jdwp squat binary missing for $(getprop ro.product.cpu.abi)"
    fi
fi

