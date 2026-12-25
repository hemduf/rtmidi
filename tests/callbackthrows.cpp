//*****************************************//
//  callbackthrows.cpp
//
//  An exception from the input callback drops its message and nothing else: the
//  thread of the system goes on, and what follows arrives. Needs virtual ports
//  (CoreMIDI, ALSA).
//  Exits 0 if it passes, 1 if it fails, 77 if there are no ports.
//*****************************************//

#include <chrono>
#include <cstdio>
#include <mutex>
#include <new>
#include <thread>
#include <vector>
#include "RtMidi.h"

typedef std::vector<unsigned char> Bytes;

static std::mutex lock;
static std::vector<Bytes> received;

static void onMessage( double, Bytes *message, void * )
{
  if ( ( *message )[1] == 1 ) throw std::bad_alloc();
  std::lock_guard<std::mutex> guard( lock );
  received.push_back( *message );
}

int main()
{
  try {
    RtMidiIn in;
    in.ignoreTypes( false, false, false );
    in.setCallback( &onMessage );
    in.openVirtualPort( "callbackthrows" );
    RtMidiOut out;
    unsigned int port = 0;
    while ( port < out.getPortCount() && out.getPortName( port ).find( "callbackthrows" ) == std::string::npos ) ++port;
    if ( port == out.getPortCount() ) return 77;
    out.openPort( port );

    std::vector<Bytes> expected;
    Bytes throws( 600, 0x11 );
    throws.front() = 0xF0;
    throws[1] = 1;
    throws.back() = 0xF7;
    Bytes sysex = throws;
    sysex[1] = 2;
    for ( const Bytes &message : { Bytes{ 0x90, 1, 100 }, Bytes{ 0x90, 60, 100 }, throws, sysex, Bytes{ 0x80, 60, 0 } } ) {
      out.sendMessage( &message );
      if ( message[1] != 1 ) expected.push_back( message );
      // One message in each call of the callback.
      std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    }
    for ( int i = 0; i < 200; ++i ) {
      std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
      std::lock_guard<std::mutex> guard( lock );
      if ( received.size() >= expected.size() ) break;
    }
    std::lock_guard<std::mutex> guard( lock );
    const bool passed = received == expected;
    std::printf( "callbackthrows: %s, %u messages of %u\n", passed ? "passed" : "FAILED",
                 (unsigned int) received.size(), (unsigned int) expected.size() );
    return passed ? 0 : 1;
  }
  catch ( const RtMidiError &error ) {
    error.printMessage();
    return 77;
  }
}
