# KVM catalogue

[Back to KVMLink](../README.md) · [Manifest schema](manifest.schema.json) · [Generated index](index.json)

A profile maps a KVM model’s keyboard shortcuts to dashboard buttons, API actions, and permissions. The catalogue is a directory of JSON manifests and images. The board downloads profiles when you install them, then stores them locally for offline use.

## Install and manage a profile

In the dashboard, open **Catalogue**, find your model, and select **Install**. Use the KVM picker to select it after installation. To install a local JSON file, use **Settings → Packages → Import a manifest**.

The standard build has eight profile slots, including the built-in DKS202-M24. Switch to another model before updating or removing the selected profile. Removing a profile revokes its API keys. The built-in recovery profile stays installed so the board always has a fallback.

## Write a profile

Use the [DKS203-M24 manifest](brands/tesmart/models/dks203-m24/manifest.json) as a starting point. Check the KVM’s manual and try the keyboard shortcuts on the switch before turning them into actions.

| Manifest fields | What they control |
| --- | --- |
| `schemaVersion`, `engine` | Use `1` and `usb-hotkeys-v1`. |
| `id`, `name`, `brand`, `model` | The stable profile ID and the way the model is shown. Optional `author` and `description` appear in the catalogue. |
| `profileVersion` | A numeric `major.minor.patch` string, such as `1.0.0`. Bump it whenever a published manifest changes, including metadata changes. |
| `hotkeys` | How often to tap the prefix and how long to hold each key or pause between keys, in milliseconds. |
| `groups` | Dashboard sections and group scopes. Each group must contain an action. |
| `actions` | The stable action ID, display label, group, prefix, up to four subsequent key presses, and unique `scopeBit`. An optional `confirm` message is shown in the dashboard before running the action. |

Key numbers are **USB HID keyboard usages**, as listed in [the firmware’s key reference](../firmware/src/kvm/hid_keys.h). The firmware taps the prefix `prefixTaps` times and then sends the listed keys in order. IDs use lowercase letters, digits, and single hyphens. Action and group IDs must be distinct within a profile. Keep existing action IDs and scope bits stable so existing scripts and keys keep their meaning. Bit `18` is reserved for log access.

Profiles can contain up to 16 groups and 62 actions, with a manifest size limit of 24 KiB. The [JSON Schema](manifest.schema.json) describes the format. The catalogue builder also checks cross-field rules and UTF-8 byte lengths.

## Submit a profile

1. Create `brands/<brand>/models/<model>/manifest.json` in this directory. If it’s a new brand, add `brands/<brand>/brand.json` with its `id` and `name`.
2. Optionally add `logo.png` to the brand directory and `photo.jpg` to the model directory. Use images you have permission to share.
3. Regenerate the index and run the catalogue tests from the repository root.

   ```bash
   python3 tools/catalog/build.py
   python3 -m unittest discover -s tools/catalog -p 'test_*.py'
   ```

4. Test the manifest on the matching KVM, then include the generated `index.json` in your pull request. CI compares published profile versions and permissions with the base branch.

## Host or test a catalogue

KVMLink’s default source is `https://kvmlink.dane.gg/catalog/`. The website serves the files in this directory from the `main` branch of the GitHub repository, caching them for a few minutes, so a merged change reaches boards without a firmware or site update. A custom source can serve the same directory over HTTPS with a certificate the board trusts (its certificate store covers Let’s Encrypt, DigiCert and Sectigo roots). In **Settings → Endpoints → Catalogue source**, enter the directory URL or its `index.json` URL. The firmware verifies each download against the size and SHA-256 digest in that index, so use a catalogue source you trust.

For a local test with a real board, start the catalogue server from the repository root.

```bash
python3 tools/catalog/server.py --host 0.0.0.0 --port 8081
```

In the board settings, use `http://192.168.1.10:8081/` with your computer’s actual LAN IP. The server generates the index from the local manifests on each request. Run the server on a trusted test network. The dashboard’s `--mock` mode already reads and serves the local catalogue, so it needs only the [web dev server](../CONTRIBUTING.md#working-on-the-web-ui).
