#!/usr/bin/env python3
"""Check resolved Kconfig values, rather than trusting unprocessed defaults."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent
PORTS = ("SHARED_IDLE", "USB_HOST", "RS485")
P = "CONFIG_POCKETOS_TAB5_"
PROFILES = ("default", "minimal", "camera-ppa", "camera-ppa-offline", "usb-ble", "rs485-ppa", "usb-ppa")

def values(path):
    out = {}
    for line in Path(path).read_text().splitlines():
        m = re.fullmatch(r"(CONFIG_[A-Za-z0-9_]+)=(.*)", line)
        if m:
            out[m[1]] = m[2]
        m = re.fullmatch(r"# (CONFIG_[A-Za-z0-9_]+) is not set", line)
        if m:
            out[m[1]] = "n"
    return out

def mismatches(profile, actual):
    want = values(ROOT / "profiles" / (profile + ".defaults"))
    want["CONFIG_IDF_TARGET"] = '"esp32p4"'
    want["CONFIG_ESP32P4_SELECTS_REV_LESS_V3"] = "y"
    want["CONFIG_ESP32P4_REV_MIN_1"] = "y"
    want["CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL"] = "n"
    want["CONFIG_BSP_LCD_USE_DMA2D"] = "n"
    want["CONFIG_BSP_LCD_DPI_BUFFER_NUMS"] = "2"
    want["CONFIG_FREERTOS_HZ"] = "1000"
    want["CONFIG_SPIRAM"] = "y"
    want["CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY"] = "y"
    want["CONFIG_FATFS_LFN_HEAP"] = "y"
    want["CONFIG_ESP_HOSTED_AUTO_CALL_INIT_BEFORE_APP_MAIN"] = "n"
    want["CONFIG_ESP_HOSTED_HOST_TRANSPORT_RESTART_ON_FAILURE"] = "n"
    want["CONFIG_ESP_HOSTED_HOST_CP_BRINGUP_ON_TIMEOUT_NONE"] = "y"
    for port in PORTS:
        want.setdefault(P + port, "n")
    return [f"{k}: expected {v}, got {actual.get(k, 'n')}" for k, v in want.items()
            if actual.get(k, "n") != v]

def main():
    if len(sys.argv) != 3 or sys.argv[1] not in PROFILES:
        raise SystemExit("usage: check-profile.py PROFILE SDKCONFIG")
    actual = values(sys.argv[2])
    wrong = mismatches(sys.argv[1], actual)
    if wrong:
        raise SystemExit("Resolved profile mismatch:\n" + "\n".join(wrong))
    print("Resolved Kconfig:", sys.argv[1], "PASS")

if __name__ == "__main__":
    main()
