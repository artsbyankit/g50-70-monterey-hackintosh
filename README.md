# Lenovo G50-70 macOS Monterey Hackintosh: OpenCore EFI

> **System:** Lenovo G50-70 (type 20351) + Intel Core i3-4030U + Intel HD 4400
> **macOS:** Monterey 12.7.6
> **OpenCore:** 1.0.8 (RELEASE / DEBUG)
> **SMBIOS:** MacBookPro11,4

<img src="images/mockup-front.png" alt="Mock-up of a Lenovo G50-70 showing the macOS Monterey desktop" width="800">

*Mock-up: a real screenshot from this laptop, placed on a product picture.*

> **New to hackintoshing?** Read **[HOW-TO-INSTALL.md](HOW-TO-INSTALL.md)**. It explains every step in plain language.

## Download

Get the EFI from the **[Releases page](../../releases/latest)**, or from the folders here:

| Folder | Use it for | Difference |
| :--- | :--- | :--- |
| [`EFI-USB-Debug/EFI`](EFI-USB-Debug/EFI) | Installing from a USB stick, and troubleshooting | DEBUG builds, text on screen, and an `opencore-*.txt` log written to the USB at every boot |
| [`EFI-SSD-Stable/EFI`](EFI-SSD-Stable/EFI) | Daily use on the SSD | RELEASE builds, Apple logo, no logs |

Install with **USB-Debug** first. Once macOS works, put **SSD-Stable** on the SSD.

> ⚠️ `SystemSerialNumber`, `MLB`, `SystemUUID` and `ROM` in `config.plist` are **placeholders**. You **must** generate your own for **MacBookPro11,4** before booting. See [HOW-TO-INSTALL.md, Step 3](HOW-TO-INSTALL.md#step-3-give-the-efi-your-own-serial-numbers).

**How these were tested:** both EFIs run on my laptop. The copies here have three differences: placeholder serials, the USB Ethernet adapter driver is off, and the built-in keyboard and trackpad drivers have their standard settings. Mine silences the keyboard because it is faulty and types by itself. Both copies pass `ocvalidate` 1.0.8.

---

## Hardware

| Component | Model |
| :--- | :--- |
| Laptop | Lenovo G50-70, type 20351, BIOS 9ACN26WW |
| CPU | Intel Core i3-4030U (Haswell, 2 cores, 4 threads) |
| Graphics | Intel HD 4400 |
| Screen | 1366x768 |
| RAM | 12 GB DDR3 |
| Audio | Conexant CX20751/2 |
| Ethernet | Realtek RTL8111GU |
| Wi-Fi / Bluetooth | Realtek RTL8723BE |
| Trackpad | Elantech, PS/2 |
| Storage | SATA SSD |

Other G50-70 models with a **4th gen Intel (Haswell)** processor may work too, but I've only tested this one. Some were sold with an extra AMD graphics chip. macOS should use the Intel graphics; if it freezes during startup, add `-wegnoegpu` to `boot-args`.

---

## What works

| Feature | Status |
| :--- | :--- |
| Install and boot | ✅ |
| Graphics (HD 4400, 1536 MB) | ✅ |
| Speakers and microphone | ✅ AppleALC, `alcid=3` |
| Webcam | ✅ |
| Screen brightness | ✅ |
| Trackpad | ✅ VoodooPS2. Gestures not checked one by one |
| SIP (System Integrity Protection) | ✅ fully enabled |
| Built-in keyboard | ⚠️ Driver on with its standard settings. I can't test typing, because my keyboard is faulty |
| Built-in Ethernet | ⚠️ Driver included and matches the chip. I can't test it, because my port gets no link even in Linux |
| SR9700 USB Ethernet adapter | ✅ With the [new driver below](#sr9700-usb-ethernet-adapter), off by default |
| Wi-Fi | ❌ No macOS driver for the Realtek card |
| Bluetooth | ❌ Not expected to work |
| Headphone jack | Should work, not tested. It uses the same audio driver as the speakers |
| HDMI | Not tested |
| Card reader (Realtek RTS5129) | Not tested. No driver included |
| Battery | ❌ My battery is dead, so I haven't set it up. No battery driver is included, so macOS won't show the charge |
| Sleep | Not tested. Sleep is often unreliable on hackintoshes, so I suggest turning it off: `sudo pmset -a sleep 0` |

<img src="images/about-this-mac.png" alt="About This Mac: macOS Monterey 12.7.6, dual-core Core i3, 12 GB memory, Intel HD Graphics 4400 1536 MB" width="600">

**If you have this laptop,** please open an [issue](../../issues) and say whether the built-in keyboard and Ethernet port work for you.

---

## BIOS settings

Press **F2** (or **Fn+F2**) right after power on. **F12** (or **Fn+F12**) opens the boot menu.

| Tab | Setting | Value |
| :--- | :--- | :--- |
| Configuration | SATA Controller Mode | **AHCI** |
| Configuration | USB Legacy | Enabled |
| Boot | Boot Mode | **UEFI** |
| Boot | Fast Boot (appears after choosing UEFI) | **Disabled** |
| Boot | USB Boot | Enabled |
| Boot | PXE Boot to LAN | Disabled |
| Security | Secure Boot (appears after choosing UEFI) | **Disabled** |

CFG Lock can't be changed in this BIOS. The EFI handles it with `AppleXcpmCfgLock`.

---

## Contents of the EFI

| Type | Files |
| :--- | :--- |
| ACPI | SSDT-PLUG, SSDT-EC, SSDT-PNLF, SSDT-HPET |
| Drivers | HfsPlus, OpenRuntime, ResetNvramEntry |
| boot-args (SSD-Stable) | `alcid=3` |
| boot-args (USB-Debug) | `-v keepsyms=1 debug=0x100 msgbuf=1048576 -liludbgall alcid=3` |

| Order | Kext | Version | Purpose |
| :--- | :--- | :--- | :--- |
| 1 | Lilu | 1.7.2 | Needed by the other patching kexts |
| 2 | VirtualSMC | 1.3.8 | Mac hardware emulation |
| 3 | SMCProcessor | 1.3.8 | CPU sensors |
| 4 | WhateverGreen | 1.7.1 | Graphics |
| 5 | AppleALC | 1.9.8 | Audio |
| 6 | RealtekRTL8111 | 3.0.4 | Built-in Ethernet |
| 7 | VoodooPS2Controller | 2.3.7 | Keyboard and trackpad |
| 8 | SR9700Ethernet | 0.1.0 | USB Ethernet adapter, **off by default** |

There is no USB port map.

---

## SR9700 USB Ethernet adapter

These cheap adapters (USB ID `0fe6:9700`, often labelled **9700** or **QTS1081B**) have no driver in Monterey, so this repo includes a new one. The source is in [`SR9700Ethernet/`](SR9700Ethernet).

**To turn it on:** in `config.plist`, go to `Kernel → Add`, find `SR9700Ethernet.kext`, set `Enabled` to `true`, and restart.

- **Speed:** I got 5.7 Mbps down and about 4.5 Mbps up. The chip only runs at USB 1.1 speed (12 Mbps at most), so don't expect more.
- **Monterey only.** It won't load on other versions.
- **It's new.** Long use and sleep haven't been tested. If it stops after sleep, unplug it and plug it back in.

Buying an adapter? Get a USB 3.0 Gigabit one with a **Realtek RTL8153** chip instead. macOS normally supports those without extra drivers.

---

## Keyboard types by itself?

It's a hardware fault, and mine has it. **Don't turn off `VoodooPS2Keyboard.kext`:** on my laptop, the trackpad stopped working too. They share one controller, and stray key data most likely gets stuck in it and blocks the trackpad.

Use the two files in [`Keyboard-off/`](Keyboard-off) instead. They ignore every key and keep the trackpad working. Inside `EFI/OC/Kexts/VoodooPS2Controller.kext/Contents/PlugIns/`:

1. Replace `VoodooPS2Keyboard.kext/Contents/Info.plist` with `VoodooPS2Keyboard-Info.plist`.
2. Replace `VoodooPS2Trackpad.kext/Contents/Info.plist` with `VoodooPS2Trackpad-Info.plist`.
3. Rename both to `Info.plist`, then restart. You'll need a USB keyboard.

---

## Troubleshooting

| Problem | Try |
| :--- | :--- |
| Stuck while starting | Boot **USB-Debug** from a USB stick. Take a photo of the last lines and check `opencore-*.txt` on the stick's EFI partition |
| USB stick not in the boot menu | Check that Boot Mode is **UEFI** and Secure Boot is **Disabled** |
| No sound | Check that `boot-args` contains `alcid=3` |
| Trackpad doesn't move | Press the touchpad key (**F6** or **Fn+F6**). Check that `VoodooPS2Keyboard.kext` is on |
| Built-in Ethernet not working | Try another cable and router port. If it gets no link in Linux or Windows either, the port is faulty |
| No internet at all | Wi-Fi won't work. Use Ethernet, a supported USB adapter, or USB tethering from an Android phone |

---

## More

- [HOW-TO-INSTALL.md](HOW-TO-INSTALL.md): step-by-step install guide
- [BUILD-LOG.md](BUILD-LOG.md): everything that was done, tested and found

## Screenshots

<img src="images/mockup-angle.png" alt="Angled mock-up of a Lenovo G50-70 showing the macOS Monterey desktop" width="800">

*Mock-up, made the same way as the one at the top.*

![macOS Monterey running on the Lenovo G50-70](images/desktop.webp)

## Credits

- [Dortania](https://dortania.github.io/OpenCore-Install-Guide/): the guide this EFI follows
- [Acidanthera](https://github.com/acidanthera): OpenCore, Lilu, VirtualSMC, WhateverGreen, AppleALC, VoodooPS2, MacKernelSDK
- [Mieze](https://github.com/Mieze/RTL8111_driver_for_OS_X): Realtek Ethernet driver
- The Linux `sr9700` driver: register details for the USB Ethernet chip
- [divpreeet/Hackintosh-EFI](https://github.com/divpreeet/Hackintosh-EFI): reference for the same laptop, no files copied

*Hackintoshing means running macOS on non-Apple hardware. Apple's license only permits macOS on Apple hardware. Use at your own risk.*
