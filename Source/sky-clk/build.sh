#!/bin/bash
set -e

ROOT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
DIST_DIR="$ROOT_DIR/dist"
CORES="$(nproc --all)"
# The overlay link step runs out of memory with high parallelism; cap it.
OVERLAY_JOBS=$(( CORES < 2 ? CORES : 2 ))
PLUGIN_NAME="sky-clk"
DEBUG=0

for arg in "$@"; do
    case "$arg" in
        -d|--debug)
            DEBUG=1
            ;;
        "")
            ;;
        *)
            DIST_DIR="$arg"
            ;;
    esac
done

# dist/ mirrors the SD card root:
#   kaihen/plugins/sky-clk/sky-clk.nso  -> /kaihen/plugins/sky-clk/
#   kaihen/plugins/sky-clk/toolbox.json -> multicore: bsdsocket's cores 0-7 (kaiHEN reads it from the folder)
#   switch/.overlays/sky-oc-overlay.ovl -> /switch/.overlays/
#   config/sky-oc/...                   -> /config/sky-oc/
#   config/ultrahand/...                -> /config/ultrahand/
# dist/ is generated output; start from empty so stale files (old Atmosphere/horizon-oc builds) don't ship.
case "$DIST_DIR" in
    ""|"/"|"$ROOT_DIR"|"$HOME")
        echo "refusing to clean DIST_DIR='$DIST_DIR'" >&2
        exit 1
        ;;
esac
rm -rf "$DIST_DIR"

echo "*** Compiling $PLUGIN_NAME (kaiHEN plugin) ***"
pushd "$ROOT_DIR/sysmodule" > /dev/null
make -j$CORES
popd > /dev/null

# kaiHEN reads toolbox.json only from the plugin's folder, and moves a loose .nso into one on start,
# so the plugin ships in its own folder. "multicore" runs it on all eight cores (bsdsocket's policy).
mkdir -p "$DIST_DIR/kaihen/plugins/$PLUGIN_NAME"
cp -vf "$ROOT_DIR/sysmodule/$PLUGIN_NAME.nso" "$DIST_DIR/kaihen/plugins/$PLUGIN_NAME/$PLUGIN_NAME.nso"
printf '{\n    "multicore": true\n}\n' > "$DIST_DIR/kaihen/plugins/$PLUGIN_NAME/toolbox.json"

echo
echo "*** Compiling sky-oc overlay ***"
pushd "$ROOT_DIR/overlay" > /dev/null
make -j$OVERLAY_JOBS OVERLAY_DEBUG=$DEBUG
popd > /dev/null

mkdir -p "$DIST_DIR/switch/.overlays"
cp -vf "$ROOT_DIR/overlay/out/sky-oc-overlay.ovl" "$DIST_DIR/switch/.overlays/sky-oc-overlay.ovl"
echo

echo "*** Copying assets ***"
mkdir -p "$DIST_DIR/config/sky-oc/profiles"
cp -vf "$ROOT_DIR/templates/settings.ini.template" "$DIST_DIR/config/sky-oc/settings.ini.template"
cp -vf "$ROOT_DIR/templates/profiles/README.ini" "$DIST_DIR/config/sky-oc/profiles/README.ini"
mkdir -p "$DIST_DIR/config/ultrahand/assets/notifications"
cp -vf "$ROOT_DIR/assets/hoc.rgba" "$DIST_DIR/config/ultrahand/assets/notifications/hoc.rgba"

echo
echo "*** Copying lang ***"
mkdir -p "$DIST_DIR/config/sky-oc/lang"
cp -vr "$ROOT_DIR/overlay/lang/." "$DIST_DIR/config/sky-oc/lang/"
echo

echo "*** Done: $DIST_DIR ***"
find "$DIST_DIR" -type f | sort
