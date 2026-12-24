<!-- Copyright (c) 2026 RBR Ltd. -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# Download from a Gen3 instrument over Wi-Fi

`wifi-auto-connect-posix-download.sh` joins the Wi-Fi network of an RBR
instrument, then runs `posix-download-wifi` from `../posixGen3`
to download the instrument's memory.
It runs on Ubuntu and Raspbian.

## What it needs

* `../posixGen3/posix-download-wifi`, built: see `../posixGen3/README.md`.
* A Wi-Fi card, and the `iw` and `dhclient` programs.
* `sudo` rights, to control the network.

## What it does to your computer

**While it runs, the computer leaves its own Wi-Fi network.**
The script stops NetworkManager, wpa_supplicant and dhcpcd if they are running,
and starts them again before it exits,
whether it finished, found no instrument, or was interrupted with Ctrl-C.

It changes nothing on the instrument.

## Running it

Turn the instrument's Wi-Fi on, then:

~~~{.sh}
$ ./wifi-auto-connect-posix-download.sh
~~~

The data is saved to `<serial number>.bin` in the current directory.
Run again, the download continues where that file ends.
