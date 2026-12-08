> # Disclaimer
>
> This project is a modified fork of [kakwa/GlobalProtect-openconnect](https://github.com/kakwa/GlobalProtect-openconnect),
> itself a fork of the [yuezk/GlobalProtect-openconnect 1.x branch](https://github.com/yuezk/GlobalProtect-openconnect/tree/1.x).
>
> # Changes from Upstream
>
> List of modifications:
> * Switch to Qt6 (kakwa)
>
> Modified in this fork, starting November 2026:
> * **CAS Login** (Prisma Access Cloud Authentication Service, e.g. `*.gpcloudservice.com` with a Microsoft login):
>   the Prelogin advertises CAS support and the embedded browser handles the `globalprotectcallback:` result.
> * **Client identity** aligned with the official client (Client OS, OS version, client version, stable Host ID).
>   The values follow the MIT-licensed `gpapi` crate of [yuezk/GlobalProtect-openconnect 2.x](https://github.com/yuezk/GlobalProtect-openconnect).
>   They can be overridden in the client settings with `clientos`, `os-version`, `client-version` and `host-id`.
> * **Persistent login profile**: the identity provider remembers your account between runs. `gpclient --reset` clears it.
> * **TLS certificate verification** of the Portal and Gateways against the system trust store, which used to be disabled.
>   For a Portal with a self-signed certificate, see [Self-signed Portal certificates](#self-signed-portal-certificates).
> * **Disconnect keeps the Gateway session**, so the next Connect usually needs no login and no 2FA code.
>   **Sign Out** ends it. See [Disconnect and Sign Out](#disconnect-and-sign-out).
> * Credentials (cookies, tokens, passwords) are redacted from the logs.
> * Build fixes for Ubuntu 26.04 (Qt 6.10, CMake 3.31) and automated tests for the request helper (`./scripts/test.sh`).

# GlobalProtect-openconnect

A GlobalProtect VPN client (GUI) for Linux based on Openconnect and built with Qt6, supports SAML auth mode, inspired by [gp-saml-gui](https://github.com/dlenski/gp-saml-gui).

<p align="center">
  <img src="https://user-images.githubusercontent.com/3297602/133869036-5c02b0d9-c2d9-4f87-8c81-e44f68cfd6ac.png">
</p>

## Features

- Similar user experience as the official client in macOS.
- Supports both SAML and non-SAML authentication modes.
- Supports automatically selecting the preferred gateway from the multiple gateways.
- Supports switching gateway from the system tray menu manually.

## Install the Debian package (Ubuntu 26.04 or newer, amd64)

Download `globalprotect-openconnect-qt_<version>_amd64.deb` from the [Releases page](https://github.com/rgrosjean/GlobalProtect-openconnect/releases) and install it with:

```sh
sudo apt install ./globalprotect-openconnect-qt_*_amd64.deb
```

The package replaces upstream's `globalprotect-openconnect` package if it is installed. It also removes Palo Alto's official client (package `globalprotect`): both clients would fight over the Tunnel's routes and DNS. To update, install a newer `.deb` the same way. When no Tunnel is up, an update restarts the GPService service so the new version takes over at once. When a Tunnel is up, the update leaves GPService running so the Tunnel stays up, and says so; the new version takes over at the next reboot, or after `sudo systemctl restart gpservice` once disconnected.

To build the package yourself, install `dpkg-dev` and the `Build-Depends` listed in `debian/control`, then run `./scripts/package.sh`. The package is written to `artifacts/`.

## Build & Install from source code

The client needs Qt 6.6 or newer. Ubuntu 26.04 or newer is supported; older releases such as Ubuntu 24.04 and Debian 12 ship Qt 6.4 and cannot build it.

Clone this repo with:

```sh
git clone https://github.com/rgrosjean/GlobalProtect-openconnect.git
cd GlobalProtect-openconnect
```

### Ubuntu/Mint

Build and install with:

```sh
./scripts/install-ubuntu.sh
```

### Other Linux

Install the Qt6 dependencies and OpenConnect:

- QtCore
- QtWebEngine
- QtWebSockets
- QtDBus
- QtSvg (and its image plugin)
- openconnect v8.x
- qtkeychain

...then build and install with:

```sh
./scripts/install.sh
```

To rebuild and reinstall after a change, run `./scripts/install.sh` (it asks for your password to install).

The build also compiles the tests when Qt6 Test and the `openssl` command are available. Run them with:

```sh
./scripts/test.sh
```

## Run

Once the software is installed, you can run `gpclient` to start the UI.

## Log in with the default browser

By default, the SAML Login and the CAS Login run in a browser embedded in the client, which keeps its own identity provider sign-in.
If you are already signed in to the identity provider in your desktop browser, for example to reach other applications behind the same identity provider, turn on "Log in with the default browser" in Settings.
The login then runs in the External Browser, your default desktop browser, and usually needs no password and no MFA code while its identity provider session is alive.
The client shows "Finish signing in in your browser" until the browser hands the result back: Open again opens the login page again, Cancel ends the Connect.

The Portal has to support it.
When the Portal answers with a login form rather than a login page, the client hands the form to the browser from `127.0.0.1` while it waits.
If the browser finishes the login but never returns to gpclient, your Portal does not: cancel and turn the setting off.
The setting applies to every Portal and Gateway, also with `--now` and `--json`, and `gpclient --reset` keeps it.

## Disconnect and Sign Out

After a login, the Gateway issues a Gateway Auth Cookie, which opens the Tunnel.
Disconnect ends the Tunnel and keeps the Gateway session: so do Quit, switching Gateway, and a restart of GPService or of the machine.
The next Connect to that Gateway reuses the Gateway Auth Cookie and usually needs no login and no 2FA code.
You usually see the login window again only once the Gateway has ended the Gateway session: when its lifetime runs out (for example 30 days), after its idle timeout without a Tunnel (for example 180 minutes), or when an administrator revokes it.
Both limits are in `~/.cache/gpclient/gpclient.log` each time a Tunnel opens (`Idle timeout is ...`, `Session authentication will expire at ...`).
After an update, Disconnect keeps the Gateway session only once GPService has restarted (see [Install the Debian package](#install-the-debian-package-ubuntu-2604-or-newer-amd64)).

Sign Out, in the tray menu and the window's menu, logs out of the Gateway, ending the Tunnel if one is up, and deletes the saved Gateway Auth Cookies.
It deletes them even when no Gateway can be reached.
If the keychain fails to delete one, the log says so and Sign Out stays enabled to try again.
The next Connect needs a login.
`gpclient --reset` and Reset also Sign Out.
Sign Out leaves the identity provider's own login (for example Microsoft) remembered; Reset clears that too.

The client keeps one Gateway Auth Cookie per Gateway in the system keychain, never in the settings file or the log.
Anyone who can read your keychain can open a Tunnel with it until the Gateway session ends.
On a shared or lent machine, use Sign Out when you are done.

## Self-signed Portal certificates

The client verifies the TLS certificate of the Portal and of every Gateway against the system trust store.
If verification fails, the connection stops and the error message names the host and the TLS error.

If your Portal uses a self-signed certificate and you trust it, add this to `~/.config/com.yuezk.qt/GPClient.conf`:

```ini
[General]
insecure-tls=true
```

This turns verification off for the Portal and all Gateways, so anyone on your network could impersonate them.
The client logs a warning on each request while it is set, and `gpclient --reset` keeps it.
Remove the line to turn verification back on.

## Passing the Custom Parameters to `OpenConnect` CLI

See [Configuration](https://github.com/yuezk/GlobalProtect-openconnect/wiki/Configuration)

## Using another VPN at the same time

When the Gateway names no DNS domains, the client sends every DNS query to the VPN's DNS servers.
Another VPN that does the same, such as GoodAccess, can take that over while it is connected.
The VPN's host names then resolve to their public addresses: web pages may still open, while SSH or Git connections time out.

List the VPN's domains in `/etc/gpservice/gp.conf`, under the section of each Gateway you connect to.
Names in these domains always resolve through this VPN, whichever VPN connects first:

```ini
[gateway1.company.com]
dns-domains=company.com

[gateway2.company.com]
dns-domains=company.com, company.internal
```

Each section is named after a Gateway address, the one in brackets in the client's Switch Gateway menu.
Put `dns-domains` under `[*]` instead to apply it to every VPN this client connects to.
Reconnect for the change to apply, then check it with `resolvectl domain gpd0`, which lists each domain as `~company.com`.

## Display the system tray icon on Gnome 40

Install the [AppIndicator and KStatusNotifierItem Support](https://extensions.gnome.org/extension/615/appindicator-support/) extension and you will see the system try icon (Restart the system after the installation).

<p align="center">
  <img src="https://user-images.githubusercontent.com/3297602/130831022-b93492fd-46dd-4a8e-94a4-13b5747120b7.png" />
<p>


## Troubleshooting

Run `gpclient` in the Terminal and collect the logs.

## [License](./LICENSE)
GPLv3
