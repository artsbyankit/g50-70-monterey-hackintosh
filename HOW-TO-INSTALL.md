# How to install this EFI (beginner guide)

This guide is for people who have **never built a hackintosh before**. Take it slowly; most problems come from skipped steps.

> ⚠️ Installing macOS this way **erases the laptop's drive**. Back up anything you want to keep.

## A few words explained

| Word | What it means |
| :--- | :--- |
| **OpenCore** | A small program that starts before macOS and makes the laptop look like a Mac |
| **EFI folder** | The folder holding OpenCore and its settings. It lives on a small hidden partition, the **EFI partition** |
| **config.plist** | OpenCore's settings file, inside `EFI/OC/` |
| **Kext** | A driver for macOS |
| **SMBIOS / serial numbers** | The identity the laptop shows to macOS and Apple. Yours must be unique |

## What you need

- A Lenovo G50-70 with a 4th gen Intel (Haswell) processor
- A **USB stick of 16 GB or more** (it will be erased)
- A Mac to make the installer (Windows works too, see Step 4)
- **A USB mouse and keyboard**, in case the built-in ones don't work
- **Internet without Wi-Fi:** the built-in Wi-Fi doesn't work in macOS. Use the Ethernet port, a supported USB adapter, or USB tethering from an Android phone
- The charger, plugged in the whole time

---

## Step 1: Download

From the **[Releases page](../../releases/latest)**, download and unzip both:

- **`EFI-USB-Debug`**: use this **first**, on the USB stick
- **`EFI-SSD-Stable`**: use this **later**, on the laptop's SSD

---

## Step 2: BIOS settings

Turn the laptop on and tap **F2** (or **Fn+F2**).

1. **Configuration tab:** SATA Controller Mode → **AHCI**
2. **Boot tab:** Boot Mode → **UEFI**. Then Fast Boot → **Disabled**, USB Boot → **Enabled**, PXE Boot to LAN → **Disabled**
3. **Security tab:** Secure Boot → **Disabled**. It only appears after you choose UEFI

Press **F10** (or **Fn+F10**) to save and exit.

---

## Step 3: Give the EFI your own serial numbers

**Don't skip this.** Both downloads have fake placeholder serials.

1. Download **[GenSMBIOS](https://github.com/corpnewt/GenSMBIOS)** (green **Code** button → **Download ZIP**) and unzip it.
2. Open **`GenSMBIOS.command`** (on Windows, `GenSMBIOS.bat`).
3. Choose **Install/Update MacSerial**, then **Generate SMBIOS**, and type **`MacBookPro11,4`**.
4. Download **[ProperTree](https://github.com/corpnewt/ProperTree)** the same way and use it to open `EFI/OC/config.plist`.
5. Go to **PlatformInfo → Generic** and replace:

   | Key in config.plist | Paste this |
   | :--- | :--- |
   | `SystemSerialNumber` | Serial |
   | `MLB` | Board Serial |
   | `SystemUUID` | SmUUID |
   | `ROM` | Apple ROM, or your Ethernet MAC address without colons |

6. Save. Do this in **both** downloads, using the **same values**.

> **Tip:** check the Serial at [checkcoverage.apple.com](https://checkcoverage.apple.com). It should say it's **not valid**. That means no real Mac uses it.

---

## Step 4: Make the macOS Monterey USB installer

- **On a Mac:** [Making the installer in macOS](https://dortania.github.io/OpenCore-Install-Guide/installer-guide/mac-install.html)
- **On Windows:** [Making the installer in Windows](https://dortania.github.io/OpenCore-Install-Guide/installer-guide/windows-install.html)

Choose **Monterey**.

---

## Step 5: Put the EFI on the USB stick

**On a Mac:**

1. Run `diskutil list` in Terminal and find your USB stick by its size, e.g. `disk4`.
2. Mount its EFI partition, using your own disk number:
   ```
   sudo diskutil mount disk4s1
   ```
3. Copy the **`EFI`** folder from inside **`EFI-USB-Debug`** onto the EFI drive that appears. It should then contain `EFI/BOOT` and `EFI/OC`.

**On Windows (Dortania's method):** copy the `EFI` folder to the root of the stick.

---

## Step 6: Start from the USB stick

1. Turn the laptop on and tap **F12** (or **Fn+F12**).
2. Choose the USB stick (**EFI USB Device**).
3. In the OpenCore menu, choose **Install macOS Monterey**.
4. Text scrolls by. That's normal, and the first start can take several minutes.

---

## Step 7: Install macOS

1. Open **Disk Utility** and choose **View → Show All Devices**.
2. Select the laptop's SSD (the top entry) and click **Erase**. Use **APFS** and **GUID Partition Map**. **This deletes everything on it.**
3. Close Disk Utility and choose **Install macOS Monterey**.
4. The laptop restarts several times. Each time, choose **macOS Installer**, or **Macintosh HD** once that's all you see.

---

## Step 8: Move the EFI to the SSD

Once the desktop works:

1. Run `diskutil list` and find the **internal** disk, e.g. `disk0`. Check its size, so you don't pick the USB stick.
2. Mount its EFI partition:
   ```
   sudo diskutil mount disk0s1
   ```
3. If there's already an `EFI` folder on it, **back it up first**. Then copy the **`EFI`** folder from **`EFI-SSD-Stable`** onto it, with **your** serials from Step 3.
4. Shut down, unplug the USB stick and start the laptop.

Keep the USB stick. If anything breaks later, you can start from it.

---

## When something goes wrong

1. Start from the USB stick with **EFI-USB-Debug**.
2. Take a photo of the screen where it stops, and save the `opencore-*.txt` file from the stick's EFI partition.
3. Check the [README's troubleshooting table](README.md#troubleshooting) and [Dortania's guide](https://dortania.github.io/OpenCore-Install-Guide/troubleshooting/troubleshooting.html).
4. Still stuck? Open an [issue](../../issues) with the photo and the log.

**Never share your config.plist with your real serials in it.**
