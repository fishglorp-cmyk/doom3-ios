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

// iOS: the log players can send (see sys/ios/ios_log.h)

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#if defined( __APPLE__ )
#include <TargetConditionals.h>
#include <mach/mach.h>
#if TARGET_OS_IPHONE
#include <os/proc.h>
#endif
#endif

#include "sys/platform.h"
#include "idlib/math/Vector.h"
#include "framework/Common.h"
#include "framework/CVarSystem.h"
#include "framework/Session_local.h"
#include "renderer/RenderWorld.h"
#include "sys/ios/ios_touch.h"
#include "sys/ios/ios_input.h"
#include "sys/ios/ios_log.h"

#define IOS_LOG_MAX			( 1024 * 1024 )	// bigger: started over
#define IOS_LOG_HITCH_MS	250.0			// a frame of play this long gets its own line
#define IOS_LOG_EVERY_MS	5000.0			// of play, between the frame rate's lines

static FILE *	logFile;
static char		logPath[1024];
static char		logStartLine[512];		// written again when the log starts over

// the frames of play since the last frame rate line
static double	lastFrameMs = -1.0;
static bool		lastInPlay;
static bool		skipNextFrame;			// (back from the background: the gap isn't a frame)
static bool		background;
static int		statFrames, statOver25, statOver50;
static double	statMs, statWorst;
static char		lastMap[256];

static double IOS_LogNowMs( void ) {
	struct timespec ts;
	clock_gettime( CLOCK_MONOTONIC, &ts );
	return ts.tv_sec * 1000.0 + ts.tv_nsec / 1.0e6;
}

// the app's memory as iOS counts it, and how much more it may have, in MB
// (" mem 812 MB, 1530 MB left")
static void IOS_LogMemory( char *out, size_t size ) {
	out[0] = '\0';
	(void)size;
#if defined( __APPLE__ )
	task_vm_info_data_t info;
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	if ( task_info( mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count ) == KERN_SUCCESS ) {
		int n = idStr::snPrintf( out, (int)size, ", mem %d MB", (int)( info.phys_footprint / ( 1024 * 1024 ) ) );
#if TARGET_OS_IPHONE
		if ( n > 0 && (size_t)n < size ) {
			idStr::snPrintf( out + n, (int)( size - n ), ", %d MB left", (int)( os_proc_available_memory() / ( 1024 * 1024 ) ) );
		}
#else
		(void)n;
#endif
	}
#endif
}

static void IOS_LogOpen( const char *mode ) {
	logFile = fopen( logPath, mode );
}

// one line, with the date and time before it, written out at once
static void IOS_LogLine( const char *fmt, ... ) {
	if ( !logFile ) {
		return;
	}
	char line[768];
	va_list args;
	va_start( args, fmt );
	idStr::vsnPrintf( line, sizeof( line ), fmt, args );
	va_end( args );

	char stamp[32];
	time_t now = time( NULL );
	struct tm t;
	localtime_r( &now, &t );
	strftime( stamp, sizeof( stamp ), "%Y-%m-%d %H:%M:%S", &t );

	// too big: started over, with the app's line first
	if ( ftell( logFile ) > IOS_LOG_MAX ) {
		fclose( logFile );
		IOS_LogOpen( "w" );
		if ( !logFile ) {
			return;
		}
		fprintf( logFile, "%s log started over (it passed 1 MB); %s\n", stamp, logStartLine );
	}
	fprintf( logFile, "%s %s\n", stamp, line );
	fflush( logFile );
}

void IOS_LogStart( const char *path, const char *app, const char *device, const char *os ) {
	idStr::snPrintf( logPath, sizeof( logPath ), "%s", path );
	IOS_LogOpen( "a" );
	if ( !logFile ) {
		return;
	}
	char mem[96];
	IOS_LogMemory( mem, sizeof( mem ) );
	idStr::snPrintf( logStartLine, sizeof( logStartLine ), "%s, %s, iOS %s", app, device, os );
	IOS_LogLine( "start: %s%s", logStartLine, mem );
}

void IOS_LogMemoryWarning( void ) {
	char mem[96];
	IOS_LogMemory( mem, sizeof( mem ) );
	IOS_LogLine( "memory warning from iOS%s", mem );
}

void IOS_LogBackground( int bg ) {
	background = bg != 0;
	skipNextFrame = true;
	char mem[96];
	IOS_LogMemory( mem, sizeof( mem ) );
	IOS_LogLine( "%s%s", background ? "to the background" : "back from the background", mem );
}

// the frame rate line, for the frames since the last
static void IOS_LogStats( void ) {
	if ( statFrames > 0 && statMs > 0.0 ) {
		char mem[96];
		IOS_LogMemory( mem, sizeof( mem ) );
		IOS_LogLine( "play: %.1f fps, avg %.1f ms, worst %.1f ms, over 25 ms %d, over 50 ms %d (%d frames)%s",
					 statFrames * 1000.0 / statMs, statMs / statFrames, statWorst, statOver25, statOver50, statFrames, mem );
	}
	statFrames = statOver25 = statOver50 = 0;
	statMs = statWorst = 0.0;
}

void IOS_LogFrame( void ) {
	if ( !logFile ) {
		return;
	}
	double now = IOS_LogNowMs();
	double ms = lastFrameMs < 0.0 ? 0.0 : now - lastFrameMs;
	lastFrameMs = now;

	// a map loaded: its name (and the game's folder)
	if ( sessLocal.mapSpawned && idStr::Icmp( sessLocal.currentMapName.c_str(), lastMap ) != 0 ) {
		idStr::Copynz( lastMap, sessLocal.currentMapName.c_str(), sizeof( lastMap ) );
		IOS_LogStats();
		char mem[96];
		IOS_LogMemory( mem, sizeof( mem ) );
		const char *game = cvarSystem->GetCVarString( "fs_game" );
		IOS_LogLine( "map %s (%s)%s", lastMap, ( game && game[0] ) ? game : "base", mem );
	} else if ( !sessLocal.mapSpawned ) {
		lastMap[0] = '\0';
	}

	// only frames of play, from one frame of it to the next (not a load, a
	// menu or the console, nor the time in the background)
	bool inPlay = IOS_InGame() != 0 && !background;
	bool counted = inPlay && lastInPlay && !skipNextFrame && ms > 0.0;
	lastInPlay = inPlay;
	skipNextFrame = false;
	if ( !counted ) {
		return;
	}
	statFrames++;
	statMs += ms;
	if ( ms > statWorst ) {
		statWorst = ms;
	}
	if ( ms > 25.0 ) {
		statOver25++;
	}
	if ( ms > 50.0 ) {
		statOver50++;
	}
	if ( ms > IOS_LOG_HITCH_MS ) {
		const idVec3 &org = IOS_ViewOrigin();
		int area = session->rw ? session->rw->PointInArea( org ) : -1;
		char mem[96];
		IOS_LogMemory( mem, sizeof( mem ) );
		IOS_LogLine( "slow frame: %.0f ms in %s at %.0f %.0f %.0f, area %d%s",
					 ms, lastMap, org.x, org.y, org.z, area, mem );
	}
	if ( statMs >= IOS_LOG_EVERY_MS ) {
		IOS_LogStats();
	}
}
