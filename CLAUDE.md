# Merlon Store

An application store for Plasma 6 that looks like that of Windows 11, a sibling of `../merlon-taskmanager`: same
conventions, and the same window and controls. Read `README.md` for what it does and what is missing.

The user sees **Store** (“Tienda”); `appstore` is the name in ids, files, packages and configuration.

## Commands

    scripts/dev.sh build            # builds in Podman, without network; the host has no compilers
    scripts/dev.sh test [-R name]   # builds and runs the tests
    scripts/shots.sh <folder> [page…]      # screenshots with the real catalogues, in an isolated session
    scripts/sandbox.sh <folder> <command…> # anything else in that session
    scripts/dev.sh rpm && scripts/rpmtest.sh <folder>    # the package and its checks
    scripts/kinoite.sh                                   # installs it on the Kinoite image; this is what CI runs

`SANDBOX_MERLON=Light|Dark` gives the Merlon theme. With `WINDOWTEST_SHOTS=/tmp/out`, `windowtest` saves each page.
In `sandbox.sh`, Flatpak installs to `<folder>/flatpak`: there you can install and remove. **Never apply changes to the
packages of the system on the host**: it really changes them.

## Structure

- `src/core`: no interface.
  - `AppStream` reads the catalogues and keeps them in a binary cache for each language. `Catalog` puts together those of
    all the remotes: search, categories, and what a card or a page shows. `AppList` is the model of every grid.
  - `FlatpakWorker`: everything that is asked of libflatpak. It blocks, so `Library` has two, each in its thread: one for
    the jobs, one after another, and another for the questions, which do not wait for a download.
  - `Library`: installed, updates and jobs, for the interface.
  - `Ostree`: everything that is asked of `rpm-ostree` (status, package changes, system updates and watching external
    transactions), one operation at a time.
  - `SystemPackages`: the RPM packages (`dnf repoquery` and `rpm -qa`) and updates on top of `Ostree`. It has its own
    `Catalog`, for the names and icons of the packages that are applications.
  - `Curated`: what comes from the network and is not needed (recommendations and ratings), kept 12 hours.
  - `Permissions`: the metadata of a Flatpak, in words that anybody understands. `PermissionSet` reads it, `Overrides` writes the
    files of `flatpak override`: only what is different from what the application came with, and leaving alone what it does
    not know. `librarytest` asks Flatpak itself whether it understands them.
  - `Connection`: whether the network answers. When it comes back, what failed is asked for again (`Picture.qml` does it for
    each picture). Anything new that uses the network has to go through its `watch()`.
- `src/app`: `Application` ties everything together and hands it to QML as `org.appstore.core`; the `.qml` files are
  `org.appstore.ui`. Colours and sizes are in `Look.qml`. `Application::page()` is what understands addresses and files.
- `UpdateNotice` (`appstore --notify-updates`) is what the timer of `data/systemd` starts, without a window.
- What is the same as in the Task Manager (`TitleBar`, `CaptionButton`, `ResizeHandles`, `Dialog`, `windowframe`…) is a copy:
  a fix there probably goes here too.
- `data/remotes`: the `.flatpakrepo` files of Flathub and FlatPark, with their keys.
- `autotests/fakerepository.h` makes a signed Flatpak repository: `librarytest` and `windowtest` install from it.

## Good to know

- What the catalogues say was written by strangers: texts are cleaned in `appstream.cpp` (only paragraphs and lists), and
  only `http(s)` addresses are kept. Do not show anything that has not gone through there as rich text.
- `QT_USE_QSTRINGBUILDER` is on: in a capture or with `auto`, `a + b` is not a `QString`, and refers to what may no
  longer be there. Write the type.
- Flatpak does not install from a remote without a key, and that is how it has to be.
- `Dialog.qml` says the height of its buttons: here, with Qt 6.12.1, `DialogButtonBox` left them without one, and they could not be
  seen. The Task Manager has the same footer without it and its buttons are fine; why they differ is not known.
- The accent of `highlighted` buttons needs an `ApplicationWindow` around them: that is why `Main.qml` is one.
- A model made of JavaScript objects makes all its items again when it changes. Where something is open or has the keyboard,
  the model is the number of them (`PermissionsPage.qml`).
- A QML property cannot start with `on` and a capital letter: it is taken for a handler.
- FlatPark packages say how much Flatpak downloads, with the binary of the developer included.
- `/run/ostree-booted` is what tells an image from a normal system.
- `QT_FORCE_STDERR_LOGGING=1` shows the messages in a terminal.

## Conventions

- Everything in the repository is in English: code, comments, documentation, scripts and commit messages.
- All visible text goes through `i18nc()` or `i18ncp()` and is translated by hand in `po/es/appstore.po`, with the words of the
  Spanish Windows. The `translations` test tells if any is missing or left over.
- No Microsoft logos or artwork that are not free.
- `.clang-format` is that of KDE.
