# Merlon Store

An application store for Plasma 6 that looks like the Microsoft Store of Windows 11: the Flatpak applications of
[Flathub](https://flathub.org) and [FlatPark](https://flatpark.org) and, in a part of its own, the RPM packages of a
system that is an image, such as Fedora Kinoite or [MerlOS](https://github.com/merl-os/merlon-os). It shares its look
with the [Merlon Control Panel](https://github.com/merl-os/merlon-control-panel) and the
[Merlon Task Manager](https://github.com/merl-os/merlon-taskmanager). Written in C++20 and QML on Qt 6 and
KDE Frameworks 6, straight on top of libflatpak.

![The home page](docs/screenshot.png)

## Features

- **Home.** What Flathub recommends today, what is popular, what is growing and what is new.
- **Apps and Games**, by category and sorted by popularity, date or name. What is in both sources is shown once, and
  its page lets you choose. Each application says where it comes from.
- **The page of each application**: pictures, description, rating, what is new, how much has to be downloaded (with the
  components that are missing) and, in plain words, what it can reach outside its sandbox.
- **Permissions**, as in Flatseal. The page of an installed application leads to them: the network, your files, the sound, the
  devices and leaving the sandbox are in sight, and everything else that Flatpak knows is under “Advanced”. What you
  change is marked, and can be left as it came. They are kept where `flatpak override` keeps them.
- **Search**, as you type and without minding accents.
- **System.** RPM packages, apart from the rest because they work in another way: they change the system. You choose
  several, they are applied together with `rpm-ostree`, and they are used after restarting. It is only shown where there
  is `rpm-ostree`. They are updated together with the system, which is up to the Settings of
  [Merlon](https://github.com/merl-os/merlon-control-panel): the store only announces and installs those of the applications.
- **Library.** What is installed, what is being downloaded and what has a new version. A notification says so once a day,
  also with the store closed.
- **Settings.** Light, dark or system theme, installing for all the accounts, and which sources are used.

Applications are installed for the account that asks for them, so no password is needed. When one is removed, so are the
components that only it used; its data only goes if you say so. If the window is closed while something is
being installed, it finishes before the program ends.

The interface is in English and Spanish.

## Install

You need Podman. It is built in a container without network access, and nothing is installed on the system.

```sh
scripts/dev.sh image        # once: prepares the container (this does need the network)
scripts/dev.sh install      # for this user only, in ~/.local
scripts/dev.sh uninstall
```

```sh
appstore games                        # opens a page directly
appstore app/org.kde.krita            # or an application
appstore system/virt-manager          # or a search among the packages of the system
xdg-open appstream:org.kde.krita      # from other programs
```

It also opens `.flatpakref` files and the “Install” buttons of flathub.org. Only the name of the application is taken from
them: what is installed is always what one of the sources has.

For a distribution, `scripts/dev.sh rpm` builds the package and `scripts/rpmtest.sh <folder>` checks it
without installing anything on the system.

## Where everything comes from

- The applications, their texts and their pictures, from the AppStream catalogue of each Flatpak remote. Those of
  Flathub and FlatPark are added to the account the first time; the ones that were already there are shown too.
- The recommendations, from the API of flathub.org, and the ratings, from [ODRS](https://odrs.gnome.org), which is what
  Discover and GNOME Software use. Whole lists are asked for: what you search for or install is not sent.
- The packages of the system, from the repositories of `dnf`, which are read without a password.

FlatPark is not part of Flathub, which has not reviewed those applications: its packages download the official
binary of each developer. The “Verified” badge is only for what Flathub has checked.

## Not done or not tested

- Changing the packages of the system has been tested with a program that takes the place of `rpm-ostree`, and not with
  the real one.
- Installing for all the accounts, which asks for the password, has not been tested.
- You can read ratings, but not write reviews.
- The answers to what applications ask while they are open (camera, location, screen) are not among the permissions: they are in
  the settings of Plasma.

## Licence

GPL-3.0-or-later. The icons and the look of the controls are those of the KDE theme in use: to look like Windows 11
it needs Merlon's (`../merlon-theme` and the icons of `../merlon-control-panel`). This project is not related to
Microsoft, Flathub or FlatPark.
