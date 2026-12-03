<div align="center">

# KVMLink

**Your offline KVM, connected!**

Control a USB hotkey KVM switch over Wi-Fi with an ESP32-S3.

[Get started](firmware/README.md) · [KVM catalogue](catalog/README.md) · [API guide](api/README.md) · [Contributing](CONTRIBUTING.md)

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

| What you need | Details |
| --- | --- |
| ESP32-S3 development board | The included build targets the **ESP32-S3-DevKitC-1 N16R8** with 16 MB flash and 8 MB octal PSRAM. |
| Hotkey-capable KVM switch | Use a KVM with a USB keyboard port that accepts the shortcuts defined in its profile. |
| USB data cable and 2.4 GHz Wi-Fi | Flash over USB, then connect the ESP32’s native USB port to the KVM’s keyboard port. |

| KVM model | Profile |
| --- | --- |
| TESmart DKS202-M24 | [Built-in recovery profile](catalog/brands/tesmart/models/dks202-m24/manifest.json) |
| TESmart DKS203-M24 | [Downloadable profile](catalog/brands/tesmart/models/dks203-m24/manifest.json) |

You can import a custom profile for another hotkey-capable model. See the [catalogue guide](catalog/README.md) for the manifest format and how to test one.

## Get started

1. Connect the board’s **USB-to-UART** port to your computer. Run the PlatformIO upload command from the repository root.

   ```bash
   pio run -d firmware -e esp32-s3-devkitc-1 -t upload
   ```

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

Report bugs on [GitHub Issues](https://github.com/danewrx/net-kvm-esp32/issues) and ask setup questions on [Discord](https://discord.gg/TJ2YXTp6fP). Include your board, KVM model, firmware version, and steps to reproduce the problem. See [Contributing](CONTRIBUTING.md) to help with firmware, dashboard, profile, or documentation changes.

KVMLink is maintained by [@danewrx](https://github.com/danewrx) and released under the [MIT License](LICENSE). You can support development through [GitHub Sponsors](https://github.com/sponsors/danewrx) or [Ko-fi](https://ko-fi.com/danewrx).
