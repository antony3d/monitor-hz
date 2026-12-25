# Monitor Hz Change v0.3.0

A lightweight Windows command-line utility to display connected monitors and change their resolution and refresh rate.

## Features
- Displays monitor names and current display modes.
- Changes resolution with `-r <width>x<height>`.
- Changes refresh rate with `-f <hz>`.
- Applies resolution and refresh rate together in one operation.
- Supports configuring two monitors or switching between two modes on one monitor with a delay.

## Usage

```cmd
monitor_hz.exe [options]

  -m <index> [index2]  Monitor index (default: 0); two indexes select two monitors
  -f <hz1> [hz2]       Refresh rate(s) in Hz
  -r <WxH> [WxH2]      Resolution(s), e.g. 1920x1080
  -d <seconds>         Delay between modes on one monitor (default: 2.0)
  -p [seconds]         Pause before exit; any key press skips the wait (default: 6.0; no pause if -p is omitted)
  -h, --help           Show help
```

Run without parameters to show help and list available monitors.

## Examples

### Change resolution only

```cmd
monitor_hz.exe -m 0 -r 1920x1080
```

### Change resolution and refresh rate together

```cmd
monitor_hz.exe -m 0 -r 1920x1080 -f 60
```

### Set different resolutions on two monitors

```cmd
monitor_hz.exe -m 0 1 -r 1920x1080 1280x720
```

A single resolution can be applied to both monitors:

```cmd
monitor_hz.exe -m 0 1 -r 1920x1080
```

### Set resolution and refresh rate on two monitors

```cmd
monitor_hz.exe -m 0 1 -r 1920x1080 1280x720 -f 60 75
```

A single frequency or resolution value is applied to both monitors.

### Switch between two modes on one monitor with a delay

Apply 1920x1080 @ 60 Hz, wait 3 seconds, then apply 1280x720 @ 50 Hz:

```cmd
monitor_hz.exe -m 0 -r 1920x1080 1280x720 -f 60 50 -d 3
```

If only one frequency or resolution value is provided, it is kept for both stages. For example, this command switches between two resolutions while leaving the current refresh rate unchanged:

```cmd
monitor_hz.exe -m 0 -r 1920x1080 1280x720
```
