# Bose audio policy

The policy manager and Binder protocol are adapted from
[lolipuru/device_xiaomi_myron-extra](https://codeberg.org/lolipuru/device_xiaomi_myron-extra/src/commit/ab1a11d4f9ce446b02a3880113d42412c59ba512/audio-policy)
by The LineageOS Project, under Apache-2.0.

The custom library is installed only for myron. Its scenario configuration
is installed under /odm/etc/audio. MiSound uses the Binder service when
automatic Dolby scenes are enabled and falls back to the manual mode if the
service is unavailable.
