# Hub

English | [Deutsch](README.de.md)

A Cloudflare Worker with one Durable Object. It holds the state of the door light,
sends every change to display and app in real time and watches the timeouts.
The messages are described in [docs/protocol.md](../docs/protocol.md).

The hub also serves the app: Cloudflare delivers the files in `public/` directly at
https://tuerampel-hub.chris-otto.workers.dev without starting the Worker.

| File | Content |
| --- | --- |
| `public/index.html` | Structure of the app |
| `public/app.js` | Connection to the hub, display, alerts on requests |
| `public/i18n.js`, `public/sprachen/` | App languages, texts per language as JSON |
| `public/app.css` | Styling, light and dark |
| `public/sw.js` | Service worker: fast start, push notifications, tap on a notification |
| `public/_headers` | Security headers |
| `src/webpush.ts` | Web Push without third-party libraries: encryption and VAPID |

## One-time setup

After this, GitHub deploys every change to `hub/` on `main` to Cloudflare
automatically. Everything works in the browser, also on the iPhone. For GitHub in
Safari, request the desktop site (address bar, "aA").

### 1. Cloudflare account

1. Create a free account at [dash.cloudflare.com](https://dash.cloudflare.com).
2. Open "Workers & Pages" on the left. The first time, Cloudflare asks for a
   `workers.dev` subdomain. Pick a name, for example `chrisotto`. The hub will be at
   `https://tuerampel-hub.<subdomain>.workers.dev`.
3. On the same page, under "Account Details", copy the **Account ID**.
4. Create the Worker once by hand: in "Workers & Pages" create a new application,
   choose the "Hello World" template, enter exactly `tuerampel-hub` as the name and
   deploy. The reason: a token from the "Edit Cloudflare Workers" template may update
   existing Workers but not create new ones. The first workflow run replaces
   "Hello World" with the hub.

### 2. API token

1. In the Cloudflare dashboard, open "Account API tokens" and choose "Create Token".
2. Use the **Edit Cloudflare Workers** template.
3. Check that the Workers permission says **Edit** (Editor), not just Read. With read
   access, deploying fails with "No access to the specified resource".
4. Under resources select only your own account, then "Continue to summary" and
   "Create Token".
5. Copy the token. Cloudflare shows it only once.

### 3. Create two keys

One key for the display, one for the app. Each is 64 random characters from 0 to 9
and a to f. On Windows in PowerShell, run this twice:

```powershell
$b = New-Object byte[] 32; [Security.Cryptography.RNGCryptoServiceProvider]::Create().GetBytes($b); ($b | ForEach-Object { $_.ToString("x2") }) -join ""
```

Keep both keys in your password manager. You enter the app key once in the iPhone
app, the display key goes into the firmware's `secrets.h`.

### 4. GitHub secrets

In the repository: Settings > Secrets and variables > Actions > "New repository
secret". Four entries, with exactly these names:

| Name | Content |
| --- | --- |
| `CLOUDFLARE_API_TOKEN` | Token from step 2 |
| `CLOUDFLARE_ACCOUNT_ID` | Account ID from step 1 |
| `HUB_DEVICE_KEY` | Display key from step 3 |
| `HUB_APP_KEY` | App key from step 3 |

### 5. Deploying

As soon as a change lands on `main`, the **Hub** workflow runs under "Actions": first
the tests and the firmware build, then "Zu Cloudflare bringen" (deploy). Finally
`test/live.mjs` checks the deployed hub: it answers, both keys are set, the firmware
is only served with the display key, and an app connection receives the status and
the push key. The state of the light stays unchanged. If a secret is missing, the
workflow stops and names it. To run it again: Actions > Hub > "Run workflow".

## The app

1. On the iPhone, open https://tuerampel-hub.chris-otto.workers.dev in Safari.
2. Share, then "Add to Home Screen". From then on it starts like an app.
3. Enter the app key once.

On a PC the same address works in the browser. Chrome and Edge offer to install it
as an app from the address bar.

### Notifications

So that a request arrives even when the app is closed:

1. Open the app from the Home Screen. iOS offers no notifications in Safari itself.
2. Tap "Turn on" at the top, then "Allow". Alternatively in Settings, "Notify on
   request".
3. In Settings, "Test notification", tap "Send" and lock the iPhone. The notification
   arrives after 5 seconds.

Each device registers on its own, a PC does the same through the browser. A request
shows up as "Someone at the door". If nobody answers, it turns into "Missed request".
Web Push cannot use a custom sound, iOS plays its default sound. If the display runs
on battery and drops to 20 %, "Battery low" arrives once.

Nothing arrives? In the iPhone Settings under Notifications, Türampel, check that
notifications are allowed and that Focus lets them through. Errors from the push
service show up in the Cloudflare dashboard under Workers, tuerampel-hub, Logs.

### Quiet hours

Settings, "Quiet hours on the display": when the display stays dark, 10 pm to 7 am by
default. The times apply at the door (Europe/Berlin), even if the phone is currently
in another time zone. The app then shows "Display asleep" at the top.

### Party mode

Settings, "Party mode": the display shows two dancing figures instead of the status
and stays on at night. A colourful banner at the top of the app shows that the party
is on, "End" switches it off.

### Log

Settings, "Log": messages from display and hub, newest first, the last 300. Warnings
are marked yellow, errors red. "Refresh" reloads, "Clear" deletes all entries.

### Language

In Settings, "App language" applies to this device only, push notifications
included. On first start the app uses the device language, otherwise English.
"Display language" switches the texts at the door, for everyone. Adding a language:
[README.md](../README.md#languages).

### Firmware

On every deploy the workflow builds the firmware from `firmware/` and puts it next to
the hub's files as `public/firmware/tuerampel.bin`. It is only served with the display
key. The workflow sets version and MD5 sum as `FIRMWARE_VERSION` and `FIRMWARE_MD5`.
In Settings, "Firmware" shows what runs on the display.

## Trying it out

The test page https://tuerampel-hub.chris-otto.workers.dev/test plays app or display.
Two tabs, or iPhone and computer side by side:

1. Tab 1: role "App", app key, Connect.
2. Tab 2: role "Display simulieren" (simulate display), display key, Connect.
3. Change the colour in tab 1: tab 2 shows it immediately.
4. On yellow or red, press "Anfragen" (request) in tab 2: tab 1 shows the request with
   a countdown.

The test page itself is in German.

## Local development

Needs Node.js 22 or newer.

```
cd hub
npm install
cp .dev.vars.example .dev.vars
npm run dev        # hub at http://localhost:8787, test page at /test
npm test           # language files, push, quiet hours, then flow test against a local hub
npm run typecheck
```

## Cost

The free Workers plan is enough. It allows Durable Objects with SQLite storage and
100,000 requests per day. The display sends its heartbeat as `ping`, which the runtime
answers itself without waking the hub.
