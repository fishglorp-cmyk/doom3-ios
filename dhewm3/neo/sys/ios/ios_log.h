/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company.

This file is part of the Doom 3 GPL Source Code ("Doom 3 Source Code").

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

===========================================================================
*/

/*
 * iOS: a small log for players to send with a bug report,
 * Documents/doom3-log.txt (Files > On My iPhone > DOOM 3 > doom3-log.txt),
 * started over once it passes IOS_LOG_MAX. It has one line as the app
 * starts (its build, the device, iOS), the map at each map load, every 5 s
 * of play the frame rate (frames per second, the average and the worst
 * frame, how many took over 25 and 50 ms), each frame of play over
 * IOS_LOG_HITCH_MS (the map, where the player is, the area), iOS's memory
 * warnings and the app going to the background and back, each with the
 * app's memory (its footprint, as iOS counts it, and how much more iOS lets
 * it have). Nothing is written in between: no file work in most frames.
 */

#ifndef __IOS_LOG_H__
#define __IOS_LOG_H__

// (sys/ios/ios_main.mm) as the app starts: the log's path and the line about it
void	IOS_LogStart( const char *path, const char *app, const char *device, const char *os );
// once a frame, after the engine's
void	IOS_LogFrame( void );
// iOS says memory is short
void	IOS_LogMemoryWarning( void );
// the app to the background (1) or back (0)
void	IOS_LogBackground( int background );

#endif /* !__IOS_LOG_H__ */
