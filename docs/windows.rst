.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Build and Run libRBR on Windows
===============================

You can build and run libRBR on Windows in two ways: under WSL2,
or under `Cygwin <https://cygwin.com/>`__.

WSL2
----

Prerequisites
~~~~~~~~~~~~~

In addition to the base WSL2 installation, you need these packages
(the names are those of Debian and Ubuntu):

- ``make`` to build the project.
- ``gcc`` to compile the library.
- ``git`` to retrieve the project source.

To reach an instrument from WSL2, forward its USB port with usbipd-win.
Its page on `WSL support <https://github.com/dorssel/usbipd-win/wiki/WSL-support>`__
says what to install.

Optionally, you can install:

- ``libsdl2-dev`` to compile the ``posix-stream-sdl`` example.
  Without it, build the Gen3 examples with ``make nosdl``.
- ``doxygen``, ``python3`` and ``pip`` to compile the library documentation,
  along with the Python packages listed in ``docs/requirements.txt``.

Cygwin
------

Prerequisites
~~~~~~~~~~~~~

In addition to the base Cygwin install,
you'll need to install these additional packages
(and their dependencies):

- ``make`` to build the project.
- ``gcc-core`` or ``clang`` to compile the library.

Optionally, you can install:

- ``doxygen``, ``python3`` and ``pip`` to compile the library documentation,
  along with the Python packages listed in ``docs/requirements.txt``.
- ``git``, to retrieve the project source.
- ``libSDL2-devel`` to successfully compile
  the ``posix-stream-sdl`` example.
  Note that the example does not launch under Cygwin.
  To build the Gen3 examples without it, use ``make nosdl``.
