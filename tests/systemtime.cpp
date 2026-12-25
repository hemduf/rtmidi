//*****************************************//
//  systemtime.cpp
//
//  RtMidiIn::getSystemTime() gives, inside the callback, the time at which the
//  system received the message, on std::chrono::steady_clock: not before it was
//  sent and not after it arrived. Needs virtual ports (CoreMIDI, ALSA).
//  Exits 0 if it passes, 1 if it fails, 77 if there are no ports.
//*****************************************//

#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
#include "RtMidi.h"

struct Message { long long system; long long arrival; };

static std::mutex lock;
static std::vector<Message> received;
static RtMidiIn *input;

static long long now()
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
}

static void onMessage( double, std::vector<unsigned char> *, void * )
{
  const Message message = { input->getSystemTime(), now() };
  std::lock_guard<std::mutex> guard( lock );
  received.push_back( message );
}

int main()
{
  try {
    RtMidiIn in;
    input = &in;
    in.ignoreTypes( false, false, false );
    in.setCallback( &onMessage );
    in.openVirtualPort( "systemtime" );
    RtMidiOut out;
    unsigned int port = 0;
    while ( port < out.getPortCount() && out.getPortName( port ).find( "systemtime" ) == std::string::npos ) ++port;
    if ( port == out.getPortCount() ) return 77;
    out.openPort( port );

    const long long tolerance = 100000; // two clocks are compared
    std::vector<unsigned char> sysex( 1000, 0x11 ), note( 3, 0x40 );
    sysex.front() = 0xF0;
    sysex.back() = 0xF7;
    note[0] = 0x90;
    for ( size_t i = 0; i < 40; ++i ) {
      const long long before = now();
      out.sendMessage( i % 4 == 3 ? &sysex : &note );
      for ( int wait = 0; wait < 2000; ++wait ) {
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
        std::lock_guard<std::mutex> guard( lock );
        if ( received.size() > i ) break;
      }
      std::lock_guard<std::mutex> guard( lock );
      if ( received.size() != i + 1 ) {
        std::printf( "message %u did not arrive\n", (unsigned int) i );
        return 1;
      }
      const Message &message = received.back();
      if ( message.system < before - tolerance || message.system > message.arrival + tolerance ) {
        std::printf( "message %u: %lld ns after it was sent, and it arrived after %lld ns\n", (unsigned int) i,
                     message.system - before, message.arrival - before );
        return 1;
      }
    }
  }
  catch ( const RtMidiError &error ) {
    std::printf( "no virtual ports: %s\n", error.getMessage().c_str() );
    return 77;
  }
  return 0;
}
