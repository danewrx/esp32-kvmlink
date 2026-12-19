<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/logo/kvmlink-logo-dark.svg">
  <img src="assets/logo/kvmlink-logo-light.svg" alt="KVMLink" width="420">
</picture>
<br><br>

**An API for offline KVMs**

Control a USB hotkey KVM switch over Wi-Fi with an ESP32-S3.

[Get started](firmware/README.md) · [Supported hardware](#hardware-and-profiles) · [KVM catalogue](catalog/README.md) · [API guide](api/README.md) · [Contributing](CONTRIBUTING.md) · [Website](https://kvmlink.dane.gg)

</div>

KVMLink gives your existing KVM a browser dashboard and an API. Switch computers from your phone, use a desktop shortcut, or trigger an action from a script. The dashboard runs on the ESP32, and your KVM continues to handle the displays and USB devices.

```mermaid
flowchart LR
    A["Browser or script"] -->|Wi-Fi · HTTP| B["ESP32-S3 running KVMLink"]
    B -->|USB keyboard hotkeys| C["KVM switch"]
    C --- D["Connected computers"]
```

The ESP32 plugs into the KVM’s keyboard port and sends the same shortcuts you’d type by hand. A **KVM profile** tells KVMLink which shortcuts the switch understands and labels the controls in the dashboard.

## What you can do

- **Control your KVM.** Switch inputs and use model-specific controls for monitor focus, USB, audio, or lighting.
- **Set up from a phone or computer.** Join the board’s setup network, choose your Wi-Fi, and set an administrator password.
- **Add accounts when you need them.** Enable multiple accounts to give other people their own operator sign-in.
- **Automate specific actions.** Give a script a scoped API key for an installed profile. The board serves interactive API documentation at `/docs`.
- **See what happened.** Check the keyboard connection, recent Wi-Fi signal, and an activity log showing actions and their source.

## Hardware and profiles

### Supported development boards

| Photo | Board | KVMLink compatibility | Where to buy |
| :---: | --- | --- | --- |
| ![Espressif ESP32-S3-DevKitC-1 board](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/_images/esp32-s3-devkitc-1-v1.1-isometric.png) | **Espressif ESP32-S3-DevKitC-1-N16R8** | 16 MB flash, 8 MB octal PSRAM, 2.4 GHz Wi-Fi. Use USB-to-UART for flashing and native USB for KVM control. [Board guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) | [Find N16R8 on AliExpress](https://www.aliexpress.com/wholesale?SearchText=ESP32-S3-DevKitC-1-N16R8) |

Choose the **N16R8** variant to match the included firmware build. You’ll also need a USB data cable for each connection and a 2.4 GHz Wi-Fi network.

### Supported KVM switches

| Photo | Model | Display setup | KVMLink profile | Where to buy |
| :---: | --- | --- | --- | --- |
| ![Front and rear of the TESmart DKS202-M24](catalog/brands/tesmart/models/dks202-m24/photo.jpg) | **TESmart DKS202-M24** | 2 PCs, 2 monitors · DisplayPort 1.4 | [Built-in recovery profile](catalog/brands/tesmart/models/dks202-m24/manifest.json) | [Buy from TESmart](https://www.tesmart.com/products/dks202-m24) |
| ![Front and rear of the TESmart DKS203-M24](catalog/brands/tesmart/models/dks203-m24/photo.jpg) | **TESmart DKS203-M24** | 2 PCs, 3 monitors · DisplayPort 1.4 | [Downloadable profile](catalog/brands/tesmart/models/dks203-m24/manifest.json) | [Buy from TESmart](https://www.tesmart.com/products/dks203-m24) |

You can import a custom profile for another hotkey-capable model. See the [catalogue guide](catalog/README.md) for the manifest format and how to test one.

## Planned support

- **Serial command support** for KVM switches with a serial control port. This would let KVMLink send model-specific commands from the same dashboard and API. We’ll document supported models, wiring, and any adapters as support is added.
- **Additional development boards**, starting with candidates in the ESP32-S2 and ESP32-S3 families that can act as a USB keyboard. Tested boards will be added to the compatibility table with the exact variant and flashing instructions.

## Get started

1. Install Python 3.12 or newer and connect the board’s **USB-to-UART** port to your computer. Run the install script and select the board’s serial port. You don’t need to clone the repository.

   ```bash
   curl -fsSL https://kvmlink.dane.gg/install | bash
   ```

   On Windows, run this in PowerShell: `irm https://kvmlink.dane.gg/install.ps1 | iex`. The script checks for Python 3.12 or newer, saves `flash.py` in `~/.kvmlink`, and runs it (you can also download [`tools/flash.py`](tools/flash.py) yourself and run it with Python). The script installs its tools, verifies the latest stable release, and flashes it with future OTA updates enabled.

2. Connect the board’s **native USB** port to your KVM’s **USB keyboard** port. On your phone or computer, join `KVMLink-Setup-XXXX` and follow the setup wizard.
3. Rejoin your normal Wi-Fi, open the dashboard address shown by the wizard, and sign in with the password you set.

See the [firmware guide](firmware/README.md) for port selection, setup troubleshooting, and account recovery. The dashboard and installed profiles work on your local network. Downloads from the default catalogue and GitHub content on the About page use the internet.

## Try it without a board

Run the mock dashboard from the repository root with Python 3.12 or newer.

```bash
python3 tools/web/dev-server.py --mock
```

Open [localhost:8080](http://127.0.0.1:8080/) and use the mock password `password123`. Try the [setup wizard](http://127.0.0.1:8080/setup) or switch scenarios in the [dev controls](http://127.0.0.1:8080/__dev).

## Community

The same guides are on the website at [kvmlink.dane.gg](https://kvmlink.dane.gg/docs), along with the supported hardware and the install command.

Report bugs on [GitHub Issues](https://github.com/danewrx/esp32-kvmlink/issues). Include your board, KVM model, firmware version, and steps to reproduce the problem. See [Contributing](CONTRIBUTING.md) to help with firmware, dashboard, profile, or documentation changes.

KVMLink is released under the [MIT License](LICENSE). You can support development through [GitHub Sponsors](https://github.com/sponsors/danewrx) or [Ko-fi](https://ko-fi.com/danewrx).
