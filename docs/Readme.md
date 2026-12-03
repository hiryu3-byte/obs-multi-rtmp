<!-- Global site tag (gtag.js) - Google Analytics -->
<script async src="https://www.googletagmanager.com/gtag/js?id=UA-163314878-1"></script>
<script>
  window.dataLayer = window.dataLayer || [];
  function gtag(){dataLayer.push(arguments);}
  gtag('js', new Date());

  gtag('config', 'UA-163314878-1');
</script>

# OBS Multi-Platform Streaming Plugin

This plugin lets you stream to several sites at the same time from OBS Studio.

**Requires OBS Studio 33.0 or newer.**

# Screenshot

![screenshot](./screenshot.jpg)


# Download

[Releases page](https://github.com/sorayuki/obs-multi-rtmp/releases/)

There is no automatic update check at the moment.


# Installing on Windows

## Installer

Run the installer as-is. Do not change the install folder.

## Zip (portable)

Extract the zip into `C:\ProgramData\obs-studio\plugins`. You should end up with
`C:\ProgramData\obs-studio\plugins\obs-multi-rtmp\obs-multi-rtmp.dll`.

(Older versions were extracted into `C:\Program Files\obs-studio`. OBS 33 marks that
location as *Legacy* and will stop loading it in OBS 34, so delete the old files from
there.)

## Uninstall

Run the installer again and choose **No** to uninstall.

If the installer doesn't remove the plugin, delete the folder
`C:\ProgramData\obs-studio\plugins\obs-multi-rtmp` yourself. Typing `%programdata%` into
the Run dialog (Win+R) opens the folder.

Note that `ProgramData` is hidden by default.


# Requirements (Windows)

Use the plugin release that matches your OBS Studio version.


# FAQ

**Q: The Multiple output dock is gone and resetting docks doesn't bring it back.**

A: This is an occasional bug with an unknown cause. You can reset the dock layout like this.

Switching to Studio Mode sometimes makes the dock reappear.

If it still doesn't show up:

1. Open **Help → Log Files → Show Log Files**
2. Close OBS
3. Open `AppData\Roaming\obs-studio` (type `%appdata%` into the Run dialog)
4. Open `user.ini` (`global.ini` on older OBS versions) in a text editor
5. Find the line `DockState=XXXXXXXX` (a long string)
6. Delete that line and save

That should fix it.


# Building

See the continuous integration scripts in the repository.


# Donate

If you find this tool useful and want to donate, here is the link. (Donations are not for
feature requests.)

## PayPal
[PayPal](https://paypal.me/sorayuki0)

## AliPay or WeChat

[AliPay](./zhi.png)

[WeChat](./wechat.jpg)
