# Input OSD

Displays an OSD on the top left of the screen when input language changes.

## How

It loops every 100ms checking if the current language is different to the one 100ms ago (ineffective! But I don't know how to hook to input language change events).

## Why

I use two monitors and the secondary monitor has no language indicator on the tray.
