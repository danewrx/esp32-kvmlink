# KVMLink API

[Back to KVMLink](../README.md) · [OpenAPI definition](openapi.json)

KVMLink serves interactive documentation at `/docs` and the OpenAPI definition at `/openapi.json` on the device. The reference covers authentication, request fields, validation rules, and response examples. Both pages are also available on the [local dev server](../CONTRIBUTING.md#working-on-the-web-ui).

## Run your first action

1. Sign in to the dashboard as an administrator. Under **Account → API keys**, select **Add key**.
2. Choose the installed KVM profile you want to control. Grant the specific action or group the integration needs. Copy the key when it appears. The board returns the full key once.
3. Use the key to list the profile’s actions, then send an action by its ID. The example uses Bash and cURL. Set `board` to the dashboard address if `kvm.local` doesn’t resolve.

   ```bash
   board=http://kvm.local
   read -rsp 'KVMLink API key: ' api_key
   printf '\n'

   curl -fsS -H "Authorization: Bearer ${api_key}" "$board/actions"
   ```

   If the returned actions include `pc1` and your key permits it, the following request sends the shortcut for PC 1. Replace the ID with one from your profile.

   ```bash
   curl -fsS -X POST -H "Authorization: Bearer ${api_key}" "$board/action/pc1"
   unset api_key
   ```

The key works against its own installed profile even if someone selects a different profile in the dashboard. Removing a profile revokes its keys. Use one key per integration so you can revoke access individually.

## Credentials and request format

| Credential | How to use it |
| --- | --- |
| API key | Use for scripts. Grant access to individual actions, action groups, all actions for the profile, or the activity log. |
| User session | Obtain from `POST /api/login`. Operators can control the KVM and change their own password. An administrator session is required for device, user, and API key management. |

Send credentials as `Authorization: Bearer <token>`. Endpoints with request bodies use `application/x-www-form-urlencoded`. In single-account mode, send the administrator password to `POST /api/login`. When multiple accounts are enabled, send both username and password.

In the interactive docs, **Set token** accepts a session token or an API key for requests. Requests run against the device serving the page, including actions that switch the attached KVM.

## Useful endpoints

| Endpoint | Use |
| --- | --- |
| `GET /health` | Read connection state, firmware version, and selected KVM. |
| `GET /actions` | Discover action IDs. Pass an API key to discover the actions for its bound profile. The list includes actions outside the key’s scopes. |
| `POST /action/{id}` | Send a shortcut using a permitted action ID. |
| `GET /api/session` | Inspect the current credential and its scopes. |
| `GET /api/scopes` | Discover scopes for key creation. Administrators can use the `kvm` query parameter to choose an installed profile. |
| `GET /log` | Read recent activity with an administrator session or a key with `log:read`. |

For a failed request, read the HTTP status and JSON `message`. A `401` means the request needs valid credentials. A `403` means the credential lacks permission. An action can return `503` if the KVM keyboard connection is unavailable. If login returns `429`, wait for the time in `Retry-After` before retrying.
