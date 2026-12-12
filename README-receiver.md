# Receiver options: tuner filter, VGA, gain file, DF11 repair

Additions for RTL-SDR receivers, and one for the decoder. Without the new options the decoder's
output is unchanged: byte-identical on a 180 s roof capture (`--raw --mlat
--fix`, `--raw --fix-2bit --no-coherent`, `--raw --mlat --fix --no-soft-fix`,
and the decoded text output with `--throttle`).

## `--tuner-bandwidth <Hz>`

Sets the R820T/R828D IF filter (`rtlsdr_set_tuner_bandwidth()`), after the
sample rate. Without it librtlsdr matches the filter to the sample rate: at
2.4 Msps the narrow state of about 2.43 MHz (IF 2.3 MHz). Any value above
about 2.43 MHz selects the tuner's 6 MHz state (IF 3.57 MHz); `3000000` is the
value stream1090 uses for it. In the 6 MHz state the signal level reported by
`--stats` is several dB lower at the same gain, so compare message counts,
not levels.

Live on a roof receiver (Pi 4, R820T stick, 66 cm whip, fixed 49.6 dB),
switching every 60 s through the gain file for an hour (14 rounds, each
setting against the mean of the neighbouring windows with librtlsdr's
default filter): `3000000` gave +3.9% messages ±0.8 (DF17 +3.8%, DF11
+3.0%, address/parity +4.5%); the median message level read 4.5 dB lower.

## `--vga-gain <0..15>` (build with `RTLSDR_BLOG=yes`)

With manual gain, librtlsdr sets the R820T's LNA and mixer from its gain
table and leaves the VGA at step 8 (16.3 dB). The RTL-SDR Blog driver, as
extended in [stream1090](https://github.com/mgrone/stream1090)
(`thirdparty/rtl-sdr-blog`, GPL v2+), can set the VGA directly. The VGA is set
again after every manual gain change, including adaptive gain steps.

    sh tools/build-rtlsdr-blog.sh     # fetches and builds ./rtlsdr-blog (static)
    make RTLSDR_BLOG=yes

The build summary then shows `RTL-SDR Blog: yes`. Without `RTLSDR_BLOG=yes`
the option is ignored with a warning.

In the same live test VGA step 9 instead of 8 raised the median message
level by 3.3 dB but not the message count: +0.1 points with the 6 MHz
filter, −1.3% ±0.6 with the default one.

## `--gain-file <path>`, reloaded on SIGHUP

Gain settings from a file, read at startup (overriding the command line) and
again on `kill -HUP`, so the gain can change without a restart: no gap in
the data, no reconnects, MLAT clients keep their clock sync. The format
follows stream1090's `.ini` (`key = value`, `#` or `;` comments, `[section]`
lines ignored); keys left out keep their current value:

    [rtlsdr]
    gain_mode = adaptive          # adaptive | agc | fixed
    gain = 49.6                   # fixed gain, or where adaptive starts
    adaptive_min_gain = 29.7
    adaptive_max_gain = 49.6
    tuner_bandwidth = 3000000     # 0: librtlsdr's default
    vga_gain = 9                  # needs RTLSDR_BLOG=yes; -1: driver's default

`adaptive` turns on `--adaptive-range` and `--adaptive-burst`; `agc` is the
top gain step, which is tuner AGC on an RTL-SDR. The signal handler only sets
a flag; the main loop, which already owns the gain (adaptive gain changes it
from there), reads the file and applies it. Each reload logs one line
starting with `gain file reloaded:`, for example

    gain file reloaded: gain_mode fixed, gain 49.6 dB (step 28)

If the file can't be read, `gain file reload failed, settings unchanged` is
logged and the decoder carries on. SIGHUP is only caught when `--gain-file`
is given; otherwise it ends the program as before.

## `--df11-repair`

The weak-bit repair of address/parity replies, also for DF11 all-call
replies. A DF11's parity is its CRC XOR the interrogator code, so the CRC
can't tell a bit error from another radar's code. One of the three weakest
bits is flipped if that leaves a code below 80, the address belongs to a
tracked aircraft, and the code is one the clean DF11 show often (at least
0.5% of them, after 1000): a radar in range rather than a chance match.

On a 180 s roof capture (2.4 Msps, `--fix`): DF11 68,332 → 69,538 (+1.8%),
all messages +0.56%, same CPU, no new addresses. The repaired DF11 carry the
same interrogator codes as the clean ones; on codes seen fewer than 20 times
among the clean ones, chance repairs would put about 273, there are none.

## Adaptive gain limits

`--adaptive-min-gain`/`--adaptive-max-gain` that name a listed gain step now
select that step: before, 29.7 and 49.6 on an R820T gave limits of 32.8 and
48.0 dB (float against double).
