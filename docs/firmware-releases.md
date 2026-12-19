# KVMLink firmware updates

ESP32-S3-DevKitC-1 boards with the 16 MB flash layout can install signed updates from GitHub Releases. The updater writes the spare application slot and leaves stored Wi-Fi settings, accounts, API keys and profiles in their existing partitions. The board reboots to apply the update. It accepts the new slot after the dashboard has started, Wi-Fi connects and stored accounts and profiles are accessible. Failing startup within a minute triggers rollback. The previous version suppresses automatic retries of that release after rollback.

## Configure publishing

1. Choose a public GitHub repository for the firmware downloads. To keep this source repository private, create a separate public repository with a default branch and set the Actions variable `KVMLINK_OTA_REPO` to `owner/repository`. Set the Actions secret `KVMLINK_OTA_PUBLISH_TOKEN` to a token with **Contents: read and write** on the public repository only. If this source repository is public and also serves downloads, the workflow uses its built-in token.
2. Generate a P-256 signing key in a secure location outside the checkout. Add the **private** PEM to the source repository's Actions secret `KVMLINK_OTA_SIGNING_KEY`. Keep an offline copy. Devices trust the corresponding public key, so use the same signing key for later releases.

   ```sh
   umask 077
   openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:prime256v1 -out /secure/path/kvmlink-private.pem
   openssl pkey -in /secure/path/kvmlink-private.pem -pubout -out /secure/path/kvmlink-public.pem
   ```

3. Merge the release workflow into `main` before tagging. Publish a stable GitHub release from `main` using a tag such as `v1.0.0`. The **Firmware release** workflow builds the tagged commit, creates a signed manifest, and attaches the application image, the manifest and a USB bundle (for example `kvmlink-esp32-s3-devkitc-1-v1.2.0-usb.zip`) to the release, or publishes them together to the public mirror. The bundle holds the bootloader, partition table and application under `firmware/`, with `flash.json` listing each file's offset and the esptool flash settings. The signed manifest includes the bundle's SHA-256. Pre-releases are skipped. For immutable releases served from the source repository, create a tag and draft release, run the workflow manually with that tag to attach assets, then publish the draft.

## Install the updater by USB

Flash an OTA-enabled baseline once using the same public repository and key as the releases. Check out the baseline release tag and use its version without the `v` prefix. Developers can still build without these variables, in which case the updater shows as unavailable.

```sh
KVMLINK_OTA_REPO=owner/public-firmware-repo \
KVMLINK_OTA_PUBLIC_KEY_FILE=/secure/path/kvmlink-public.pem \
KVMLINK_RELEASE_VERSION=1.0.0 \
pio run -d firmware -e esp32-s3-devkitc-1 -t upload
```

The GitHub release `.bin` is the application image for the OTA slot. For a USB flash, use `tools/flash.py` or the files in the release's USB bundle, so the correct bootloader and partition table are included.

## Test on one board

Publish a newer stable release and open **Settings → Firmware updates** as the administrator. Select **Check for updates**, confirm the version, then choose **Install update**. After the reboot, sign in again and check the installed version. Confirm that the board reconnects and retains its settings and profiles. Test rollback on a spare board before enabling unattended updates. **Install automatically** is off by default and checks approximately every six hours when enabled.

The dashboard can be previewed without a board using `python3 tools/web/dev-server.py --mock`. The simulator offers a sample update from `1.0.0` to `1.0.1`.
