# Hackintosh build log: Lenovo G50-70

macOS Monterey 12.7.6 with OpenCore 1.0.8 on a Lenovo G50-70 (Intel Haswell). Serial numbers, network addresses and account details are left out.

**Status on 23 December 2026:** Monterey 12.7.6 is installed and in use with the Stable EFI.

## Hardware

| Part | Details | macOS status |
|---|---|---|
| Model | Lenovo G50-70, type 20351, board Lancer 5A2 | |
| BIOS | 9ACN26WW, 31 July 2014 | Boots OpenCore in UEFI mode |
| CPU | Intel Core i3-4030U, Haswell, 2 cores, 4 threads | Works, reported correctly as a 1.9 GHz dual-core Core i3 |
| Graphics | Intel HD 4400, `8086:0a16` | Works. Reported as Intel HD Graphics 4400, 1536 MB |
| Screen | 15.3 inch, 1366x768 | Works in the installer |
| Memory | 12 GB DDR3-1600 (4 + 8) | Works, all 12 GB reported |
| SSD | Crucial BX500 120 GB, SATA | Erased as APFS. Has a history of connection errors |
| Audio | Conexant CX20751/2, `14f1:510f` | Speakers and microphone work with `alcid=3`. Headphone jack not tested |
| Built-in LAN | Realtek RTL8111GU, `10ec:8168` | Not tested. No link in Ubuntu either, so the port is probably faulty |
| Wi-Fi | Realtek RTL8723BE, `10ec:b723` | No macOS driver |
| Bluetooth | Realtek RTL8723B, `0bda:b728` | Not expected to work |
| USB LAN adapter | SR9700, `0fe6:9700` | **Works** with our own driver, `SR9700Ethernet.kext` |
| Trackpad | Elantech PS/2 | **Working**, with the keyboard driver on and every key ignored |
| Built-in keyboard | PS/2, types by itself | Kept silent on purpose: driver on, every key ignored |
| Webcam | Lenovo EasyCamera, `13d3:5727` | Works |
| Card reader | Realtek RTS5129, `0bda:0129` | Not tested |
| Battery | Dead | Charger must stay connected. No battery driver in the EFI |
| Screen hinge | Broken | Keep the lid still; the screen cable usually runs through the hinge area |

## BIOS settings

| Tab | Setting | Before | Now |
|---|---|---|---|
| Configuration | USB Legacy | Enabled | Enabled |
| Configuration | Wireless | Enabled | Enabled |
| Configuration | SATA Controller Mode | AHCI | AHCI |
| Configuration | Power Beep | Disabled | Disabled |
| Configuration | Intel Virtual Technology | Disabled | Disabled |
| Configuration | BIOS Back Flash | Enabled | Enabled |
| Configuration | Hotkey Mode | Enabled | **Disabled** (personal choice) |
| Boot | Boot Mode | Legacy Support | **UEFI** |
| Boot | Fast Boot | Hidden until Boot Mode is UEFI | **Disabled** |
| Boot | USB Boot | Enabled | Enabled |
| Boot | PXE Boot to LAN | Enabled | **Disabled** (advised, not confirmed) |
| Boot | EFI boot order | | EFI USB Device, then the internal drive |
| Security | Secure Boot | Hidden until Boot Mode is UEFI | **Disabled** |

## EFI

Follows Dortania's OpenCore guide for Haswell laptops.

| Area | Setting |
|---|---|
| OpenCore | 1.0.8 (DEBUG in EFI-USB-Debug, RELEASE in EFI-SSD-Stable) |
| Mac model | MacBookPro11,4 |
| ACPI tables | SSDT-PLUG, SSDT-EC, SSDT-PNLF, SSDT-HPET |
| ACPI patches | HPET `_CRS` to `XCRS`, RTC IRQ 8 removal, TIMR IRQ 0 removal |
| Graphics | `AAPL,ig-platform-id` 0600260A, `device-id` 12040000, `framebuffer-patch-enable` 01000000, `framebuffer-cursormem` 00009000 |
| Booter quirks | AvoidRuntimeDefrag, EnableSafeModeSlide, EnableWriteUnprotector, FixupAppleEfiImages, ProvideCustomSlide, SetupVirtualMap |
| Kernel quirks | AppleXcpmCfgLock, DisableIoMapper, DisableLinkeditJettison, PanicNoKextDump, PowerTimeoutKernelPanic |
| UEFI quirks | EnableVectorAcceleration, IgnoreInvalidFlexRatio, ReleaseUsbOwnership, RequestBootVarRouting |
| UEFI drivers | HfsPlus, OpenRuntime, ResetNvramEntry |
| Boot arguments | Debug: `-v keepsyms=1 debug=0x100 msgbuf=1048576 -liludbgall alcid=3`. Stable: `alcid=3` |
| Security | SIP on, SecureBootModel Default |
| Logging | Debug: Target 67, AppleDebug, ApplePanic and SysReport on. Stable: off |

| Kext | Version | Purpose |
|---|---|---|
| Lilu | 1.7.2 | Needed by the other patching kexts |
| VirtualSMC, SMCProcessor | 1.3.8 | Mac hardware emulation, CPU sensors |
| WhateverGreen | 1.7.1 | Graphics |
| AppleALC | 1.9.8 | Audio |
| RealtekRTL8111 | 3.0.4 | Built-in LAN |
| VoodooPS2Controller | 2.3.7 | Trackpad. Its keyboard plug-in was off for the install. On this laptop it is now on, with every key ignored. In the EFIs here the keyboard works normally |

## Timeline

### 23 December 2026, before the install
1. Ran Ubuntu on the laptop to list the hardware and save its ACPI tables.
2. Found 17,893 SATA transfer (CRC) errors on the SSD. SMART passed with no reallocated blocks, which points to the connection, not the drive. Linux had dropped the link from 6.0 to 3.0 Gb/s.
3. Downloaded Monterey 12.7.6 from Apple. Its size and Apple signature were correct.
4. Made the USB installer with Apple's `createinstallmedia`.
5. Built the EFI. `ocvalidate` found no issues, and all 35 files on the USB matched the originals.
6. Turned off the built-in keyboard's driver because it types by itself.
7. Tested a USB LAN adapter (QTS1081B, SR9700 chip, `0fe6:9700`). It works in Ubuntu. No working Monterey driver was found, so none was added then. A new driver was written later (see below).

### First boot
1. Changed the BIOS settings above.
2. Started OpenCore from the USB and chose **Install macOS Monterey**.
3. Verbose text ran without stopping, including the `validate_root_image` check of `BaseSystem.dmg`.
4. **Reached the installer on the first try**, with a smooth display.

### Install
1. Erased the SSD as APFS. The SSD was not reseated first.
2. Installed Monterey 12.7.6 and reached the desktop. The installer restarted and carried on from the OpenCore menu.
3. Confirmed on the desktop: graphics, memory, processor, speakers and microphone.

### Boot log review
Checked the OpenCore logs from all six startups (one into the installer, two into macOS Installer, three into Macintosh HD).

- All six handed over to macOS normally. No panic files were saved.
- All kexts loaded, and the ACPI and kernel patches were applied.
- CFG Lock is on in this BIOS, so `AppleXcpmCfgLock` is needed.
- Nothing needed fixing. The remaining "Not Found" lines are normal checks for things this laptop doesn't have, such as Windows and Apple firmware features.
- Optional: OpenCore says `ProvideCustomSlide` isn't needed on this laptop. Left on for now.
- These logs end when macOS starts, so errors inside macOS still need checking.

### Debug and Stable EFIs
- 23 December 2026: both `EFI-USB-Debug` and `EFI-SSD-Stable` start Monterey on the laptop with no problems reported. `EFI-SSD-Stable` is the one in use.
- The USB LAN driver works too (see below).

### Trackpad
- Elantech version 4 on PS/2, which VoodooPS2 2.3.7 supports. Ubuntu detected it. It didn't work in macOS with `VoodooPS2Keyboard.kext` switched off.
- Likely cause, from reading the driver source: the keyboard and trackpad share one controller. With the keyboard driver off, its interrupt is never switched on, so a stray key can stay in the controller and block trackpad data. This keyboard types by itself.
- Fix: keyboard driver on, all keys mapped to nothing, and `QuietTimeAfterTyping` set to 0 for the trackpad. Checked every key code against the driver's own parser: none are passed on.
- **Confirmed on the laptop on 23 December 2026:** the trackpad works. Individual gestures haven't been checked.

### USB LAN adapter driver (experimental)
1. Monterey has no driver for the SR9700 chip. The two open-source drivers found had serious faults: one never starts receiving, the other trusts packet lengths sent by the adapter.
2. Wrote a small new driver, `SR9700Ethernet/`, using Apple's current USB interface and the register details in the Linux driver.
3. Checked it against the Monterey 12.7.6 kernel: all 424 functions it needs are there, and the class layout matches.
4. Its packet reader handled 3 million random packets with memory checking on, without errors.
5. **Confirmed on the laptop on 23 December 2026:** the adapter works in Monterey, on the driver's first run on real hardware.
6. It is limited to Monterey and off by default. `config.plist` turns it on under `Kernel > Add`.
7. Google speed test on the laptop: 5.7 Mbps down, about 4.5 Mbps up, on a 40 Mbps connection. The adapter is the limit, because its chip only runs at USB 1.1 speed.
8. Not checked yet: long use, unplugging while in use, and sleep. The driver has no sleep handling, so the adapter may need replugging after sleep. The adapter itself tops out at 12 Mbit/s.

### Built-in LAN check
- The chip is an RTL8111GU. RealtekRTL8111 3.0.4 names it as supported and matches its hardware ID.
- All 476 kernel functions the driver needs exist in Monterey 12.7.6.
- This laptop's port gets no link even in Ubuntu, so the driver has not been proven with a live connection.

## Known problems

- The SSD connection errors haven't been fixed. Suspect them first if the install or macOS freezes.
- Wi-Fi has no macOS driver.
- The built-in LAN port got no link, even in Ubuntu.
- The USB ports haven't been mapped.

## Still to test

- [x] Install finishes and reaches the desktop
- [ ] Boot files copied to the SSD, so it starts without the USB
- [x] Graphics acceleration (1536 MB reported)
- [x] Speakers and microphone
- [ ] Headphone jack
- [x] Trackpad
- [ ] Trackpad gestures
- [x] Brightness control
- [ ] Sleep and wake (not planned, keeping sleep off instead)
- [ ] All USB ports
- [x] Webcam
- [ ] Card reader
- [ ] HDMI picture and sound
- [ ] Built-in LAN, and phone USB tethering
- [ ] Shut down and restart
- [ ] Reseat the SSD and compare the error count with 17,893

## Credits

- [Dortania's OpenCore Install Guide](https://dortania.github.io/OpenCore-Install-Guide/)
- [Acidanthera](https://github.com/acidanthera): OpenCore, Lilu, VirtualSMC, WhateverGreen, AppleALC, VoodooPS2
- [Mieze](https://github.com/Mieze/RTL8111_driver_for_OS_X): RealtekRTL8111
- [divpreeet/Hackintosh-EFI](https://github.com/divpreeet/Hackintosh-EFI): used as a reference for the same model, no files copied
