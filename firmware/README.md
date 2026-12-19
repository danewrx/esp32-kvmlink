# Firmware and first setup

[Back to KVMLink](../README.md) · [KVM catalogue](../catalog/README.md) · [API guide](../api/README.md)

## Install a release

Install Python 3.12 or newer, connect the board’s **USB-to-UART** port with a data cable, then run the install script. You don’t need to clone the repository.

```bash
curl -fsSL https://kvmlink.dane.gg/install | bash
```

On Windows, run this in PowerShell: `irm https://kvmlink.dane.gg/install.ps1 | iex`. The script checks for Python 3.12 or newer, saves `flash.py` in `~/.kvmlink`, and runs it (you can also download [`tools/flash.py`](../tools/flash.py) yourself and run it with Python). Select the board’s serial port and confirm the installation. The script installs its tools in `~/.kvmlink/flasher`, verifies the release signature and checksum, and flashes the release's signed USB bundle. Releases published before the bundle existed are prepared with PlatformIO instead, which downloads build tools and can take several minutes on the first run. Future OTA updates are configured automatically.

The supported board is the **ESP32-S3-DevKitC-1 N16R8**. The script checks the ESP32-S3 chip and 16 MB flash size before writing. Confirm the N16R8 variant on your board.

Use `--version v1.0.0` to install a particular stable release, `--port COM4` or `--port /dev/ttyUSB0` to select a port directly, and `--prepare-only` to verify the downloads and build without accessing a device. Existing Wi-Fi settings, accounts, API keys, and downloaded profiles are kept.

## Build from source

Install [PlatformIO Core](https://docs.platformio.org/en/stable/core/installation/index.html) or use the PlatformIO extension for VS Code. The firmware project is in `firmware/`. Run these commands from the repository root.

1. Check that your board matches the [configured ESP32-S3 target](platformio.ini). The default environment uses 16 MB flash and 8 MB octal PSRAM.
2. Connect the board’s **USB-to-UART** port to your computer with a data cable. This is the programming and serial log connection. The **ESP32-S3 USB** port is used as the KVM keyboard connection. [Espressif board guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)
3. Build and upload with this command.

   ```bash
   pio run -d firmware -e esp32-s3-devkitc-1 -t upload
   ```

   To build only, omit `-t upload`. With several serial devices connected, run `pio device list` and add `--upload-port` with the board’s port. [PlatformIO command reference](https://docs.platformio.org/en/stable/core/userguide/cmd_run.html)

## First setup

1. Connect the ESP32’s **native USB** port to the **USB keyboard** port on the KVM. Check the KVM’s port labels or manual if it has several USB ports.
2. Join `KVMLink-Setup-XXXX` from your phone or computer. The suffix identifies the board. If the setup screen doesn’t open automatically, visit `http://192.168.4.1/setup` while connected to the setup network.
3. Select your 2.4 GHz Wi-Fi network or use **Join another network**. Enter its password if required and wait for the connection tick.
4. Set and confirm a dashboard password, then select **Finish setup**. New setups create an administrator named `admin`. The normal sign-in screen asks only for the password when multiple accounts are off.
5. Rejoin your normal Wi-Fi and open the dashboard address shown by setup. You can also try `http://kvm.local/` on networks that support mDNS.

On the dashboard, confirm that **Keyboard connected** appears and that the selected profile matches your KVM. The DKS202-M24 is available immediately. Install or import another model’s profile before selecting it. [Catalogue guide](../catalog/README.md)

Keep the HTTP dashboard on a trusted local network. If you share the device, go to **Settings → Access → Multiple accounts** and add operators on the **Users** page. When that mode is enabled, use your administrator username and password to sign in.

## Troubleshoot setup and connection

| Symptom | What to check |
| --- | --- |
| No upload port appears | Use the USB-to-UART port and a data cable. Close any app already using the serial port, then check `pio device list`. |
| Upload can’t connect | Hold **BOOT**, press and release **RESET**, then release **BOOT** and retry the upload. [Espressif download mode instructions](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/establish-serial-connection.html) |
| Setup network is missing | The setup network opens when the board needs Wi-Fi or an account. If initial setup timed out, restart the board to reopen it. |
| The wizard can’t connect to Wi-Fi | Confirm that the network offers 2.4 GHz and that the password is correct. If your phone leaves the setup network because it has no internet access, rejoin it. |
| Dashboard address is unknown | Use the board’s IP from the router’s client list or the serial log. Device addresses can change after a restart. |
| Keyboard shows as disconnected | Check the data cable between the board’s native USB port and the KVM’s keyboard port. |
| An action runs without switching | Check the selected model and whether its hotkeys are enabled. A successful API response means KVMLink sent the shortcut. Verify the resulting input on the KVM. |

To watch the boot log, connect to the USB-to-UART port at 115200 baud and restart the board.

```bash
pio device monitor --baud 115200
```

Look for `Wi-Fi connected: IP …` on a configured board, or `Setup network … at …` during setup.

## Reset and recovery

The **BOOT** button also provides two recovery actions while the device is running. Both remove accounts and API keys. Choose the shorter reset if you only need to set a new administrator password.

| Hold BOOT, then release | What gets cleared |
| --- | --- |
| About **3 seconds**, when the LED turns **amber** | Accounts and API keys. The board keeps Wi-Fi and installed profiles. |
| About **10 seconds**, when the LED turns **red** | Accounts, API keys, Wi-Fi, device settings, and downloaded profiles. The built-in profile remains available. |

After the board restarts, join the setup network again. Account recovery skips the Wi-Fi step if the board kept its network settings.
