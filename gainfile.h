// Part of dump1090, a Mode S message decoder for RTLSDR devices.
//
// gainfile.h: gain settings from a file, reloaded on SIGHUP
//
// This file is free software: you may copy, redistribute and/or modify it
// under the terms of the GNU General Public License as published by the
// Free Software Foundation, either version 2 of the License, or (at your
// option) any later version.

#ifndef GAINFILE_H
#define GAINFILE_H

void gainfileInit();
void gainfilePoll();

#endif
