//*****************************************//
//  sysexlimit.cpp
//
//  Checks RTMIDI_MAX_SYSEX_SIZE: a SysEx up to the limit arrives, a longer one
//  is dropped whole, and what follows it arrives. It compiles RtMidi.cpp with a
//  small limit, and needs virtual ports (CoreMIDI, ALSA).
//  Exits 0 if it passes, 1 if it fails, 77 if there are no ports.
//*****************************************//

#define RTMIDI_MAX_SYSEX_SIZE 1000
#include "../RtMidi.cpp"

#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

typedef std::vector<unsigned char> Bytes;

static std::mutex lock;
static std::vector<Bytes> received;

static void onMessage( double, Bytes *message, void * )
{
  std::lock_guard<std::mutex> guard( lock );
  received.push_back( *message );
}

static Bytes sysex( size_t size )
{
  Bytes message( size, 0x11 );
  message.front() = 0xF0;
  message.back() = 0xF7;
  return message;
}

int main()
{
  try {
    RtMidiIn in;
    in.ignoreTypes( false, false, false );
    in.setCallback( &onMessage );
    in.openVirtualPort( "sysexlimit" );
    RtMidiOut out;
    unsigned int port = 0;
    while ( port < out.getPortCount() && out.getPortName( port ).find( "sysexlimit" ) == std::string::npos ) ++port;
    if ( port == out.getPortCount() ) return 77;
    out.openPort( port );

    std::vector<Bytes> expected;
    const Bytes note = { 0x90, 60, 100 };
    for ( size_t size : { 1000, 1001, 999, 1700, 60000, 3 } ) {
      const Bytes message = sysex( size );
      out.sendMessage( &message );
      out.sendMessage( &note );
      if ( size <= 1000 ) expected.push_back( message );
      expected.push_back( note );
    }
    // One whose last piece holds only the F7.
    const Bytes long_one = sysex( 5000 );
    out.sendMessage( long_one.data(), 4999 );
    out.sendMessage( long_one.data() + 4999, 1 );
    out.sendMessage( &note );
    expected.push_back( note );

    for ( int i = 0; i < 200; ++i ) {
      std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
      std::lock_guard<std::mutex> guard( lock );
      if ( received.size() >= expected.size() ) break;
    }
    std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    std::lock_guard<std::mutex> guard( lock );
    const bool passed = received == expected;
    std::printf( "sysexlimit: %s, %u messages of %u\n", passed ? "passed" : "FAILED",
                 (unsigned int) received.size(), (unsigned int) expected.size() );
    return passed ? 0 : 1;
  }
  catch ( const RtMidiError &error ) {
    error.printMessage();
    return 77;
  }
}
