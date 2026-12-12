// Part of dump1090, a Mode S message decoder for RTLSDR devices.
//
// gainfile.c: gain settings from a file (--gain-file), read at startup and
// again on SIGHUP, so the gain can change without a restart.
//
// This file is free software: you may copy, redistribute and/or modify it
// under the terms of the GNU General Public License as published by the
// Free Software Foundation, either version 2 of the License, or (at your
// option) any later version.
//
// This file is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
// General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.

// File format (as stream1090's .ini): "key = value" lines, '#' or ';'
// comments, [section] lines ignored. Keys left out keep their current value.
//
//   gain_mode         = adaptive | agc | fixed
//   gain              = <dB>   fixed gain, or where adaptive starts
//   adaptive_min_gain = <dB>
//   adaptive_max_gain = <dB>
//   tuner_bandwidth   = <Hz>   (rtlsdr; 0: librtlsdr's default)
//   vga_gain          = <0..15> (rtlsdr built with RTLSDR_BLOG=yes; -1: driver's)
//
// adaptive means --adaptive-range plus --adaptive-burst; agc is the top gain
// step, which is tuner AGC on an RTL-SDR.

#include "dump1090.h"
#include "gainfile.h"

#include <ctype.h>
#include <signal.h>

static volatile sig_atomic_t reload_requested;

static void sighupHandler(int dummy)
{
    MODES_NOTUSED(dummy);
    reload_requested = 1;   // acted on by gainfilePoll() in the main loop
}

static char *trim(char *s)
{
    while (isspace((unsigned char) *s))
        ++s;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char) e[-1]))
        *--e = 0;
    return s;
}

// Read the file into Modes (and the SDR's own settings); false if it can't be read
static bool readGainFile(const char **mode)
{
    FILE *f = fopen(Modes.gain_file, "r");
    if (!f) {
        fprintf(stderr, "gain file: can't open %s: %s\n", Modes.gain_file, strerror(errno));
        return false;
    }

    char line[256];
    int lineno = 0;
    *mode = NULL;
    while (fgets(line, sizeof(line), f)) {
        ++lineno;
        char *s = trim(line);
        if (!*s || *s == '#' || *s == ';' || *s == '[')
            continue;
        char *eq = strchr(s, '=');
        if (!eq) {
            fprintf(stderr, "gain file: line %d ignored: %s\n", lineno, s);
            continue;
        }
        *eq = 0;
        char *key = trim(s);
        char *value = trim(eq + 1);

        if (!strcmp(key, "gain_mode")) {
            if (!strcmp(value, "adaptive")) {
                Modes.adaptive_range_control = Modes.adaptive_burst_control = true;
                *mode = "adaptive";
            } else if (!strcmp(value, "agc") || !strcmp(value, "fixed")) {
                Modes.adaptive_range_control = Modes.adaptive_burst_control = false;
                *mode = !strcmp(value, "agc") ? "agc" : "fixed";
            } else {
                fprintf(stderr, "gain file: unknown gain_mode '%s', ignored\n", value);
            }
        } else if (!strcmp(key, "gain")) {
            Modes.gain = atof(value);
        } else if (!strcmp(key, "adaptive_min_gain")) {
            Modes.adaptive_min_gain_db = atof(value);
        } else if (!strcmp(key, "adaptive_max_gain")) {
            Modes.adaptive_max_gain_db = atof(value);
        } else if (!sdrSetOption(key, value)) {
            fprintf(stderr, "gain file: line %d: unknown key '%s', ignored\n", lineno, key);
        }
    }
    fclose(f);

    if (*mode && !strcmp(*mode, "agc"))
        Modes.gain = MODES_LEGACY_AUTO_GAIN;
    return true;
}

// Gain step for Modes.gain, chosen as rtlsdrOpen() does
static int gainStep()
{
    int max = sdrGetMaxGain();
    if (Modes.gain == MODES_LEGACY_AUTO_GAIN)
        return max;
    int best = 0;
    for (int i = 1; i <= max; ++i) {
        if (fabs(sdrGetGainDb(i) - Modes.gain) < fabs(sdrGetGainDb(best) - Modes.gain))
            best = i;
    }
    return best;
}

// After option parsing, before the SDR is opened: the file overrides the command line
void gainfileInit()
{
    if (!Modes.gain_file)
        return;

    const char *mode;
    if (!readGainFile(&mode))
        exit(1);

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sighupHandler;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGHUP, &sa, NULL);
}

// From the main loop (the thread that owns the gain): apply a reload requested by SIGHUP
void gainfilePoll()
{
    if (!reload_requested)
        return;
    reload_requested = 0;

    const char *mode;
    if (!readGainFile(&mode)) {
        fprintf(stderr, "gain file reload failed, settings unchanged\n");
        return;
    }

    if (sdrGetMaxGain() < 0) {
        fprintf(stderr, "gain file reloaded: this SDR has no gain control\n");
        return;
    }

    // sets the gain (and VGA) even if the step is unchanged
    int step = sdrSetGain(gainStep());
    adaptive_reconfigure();

    fprintf(stderr, "gain file reloaded: gain_mode %s, gain %.1f dB (step %d)\n",
            (Modes.adaptive_range_control || Modes.adaptive_burst_control) ? "adaptive" :
            (step == sdrGetMaxGain() ? "agc" : "fixed"),
            sdrGetGainDb(sdrGetGain()), sdrGetGain());
}
