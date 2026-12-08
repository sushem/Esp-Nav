# PlatformIO post-build script: writes firmware-merged.bin (bootloader + partition
# table + boot_app0 + app) so Wokwi boots with the same huge_app layout as the board.
Import("env")


def merge_bin(source, target, env):
    images = env.Flatten(env.get("FLASH_EXTRA_IMAGES", []))
    images += ["$ESP32_APP_OFFSET", "$BUILD_DIR/${PROGNAME}.bin"]
    env.Execute(" ".join([
        '"$PYTHONEXE"', '"$OBJCOPY"', "--chip", "esp32", "merge_bin",
        "-o", '"$BUILD_DIR/firmware-merged.bin"',
        "--flash_mode", "dio", "--flash_size", "4MB",
    ] + images))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_bin)
