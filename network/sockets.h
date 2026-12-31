// The system's own network calls, the same on Mac, Linux and Windows. None of them ever waits, but for network_look_up: each answers at once with what is there.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef intptr_t Socket;
#define NO_SOCKET ((Socket)-1)

// An address as four numbers, 127.0.0.1, with the first in the highest place, and the door (port) of a program there.
typedef struct Address {
    uint32_t host;
    uint16_t port;
} Address;
// Reads "127.0.0.1:8690" and answers how many letters that took; 0 when it is none.
int address_read(const char *text, Address *address);
enum { THIS_COMPUTER = 0x7F000001 };

typedef enum { SOCKET_BUSY, SOCKET_READY, SOCKET_BROKEN } SocketState;
enum { SOCKET_NOTHING = 0, SOCKET_ENDED = -1, SOCKET_FAILED = -2 };      // what sending and receiving answer besides a number of bytes

// Only this computer can be reached until the player goes online elsewhere. Everything that opens a socket asks this first.
void network_allow_outside(bool allowed);
bool network_may_reach(uint32_t host);
void network_stay_here(void);                             // for tests: whatever is allowed later, only this computer is reached
bool network_is_home(uint32_t host);                      // an address that only exists within a home or an office, or this computer's own

Socket socket_connect(Address to);                        // begins; socket_state tells how it went
SocketState socket_state(Socket s);
int32_t socket_send(Socket s, const void *bytes, int32_t size);
int32_t socket_receive(Socket s, void *to, int32_t most);
void socket_close(Socket s);

Socket socket_listen(Address *at);                        // port 0: any free one, which is written back
Socket socket_accept(Socket listening, Address *from);    // NO_SOCKET when nobody knocks

// Messages without a line: each goes by itself, to one computer or to all of the player's own network, and may get lost.
enum { EVERYBODY_HERE = (int32_t)0xFFFFFFFF };
Socket socket_open_post(Address *at);                     // port 0: any free one, which is written back
bool socket_post(Socket s, Address to, const void *bytes, int32_t size);
int32_t socket_take_post(Socket s, Address *from, void *to, int32_t most);      // SOCKET_NOTHING when there is none
uint32_t network_own_host(void);                          // this computer's address in the player's own network, else THIS_COMPUTER
uint64_t network_milliseconds(void);                      // a clock that only goes forward
bool network_is_past(uint64_t since, uint32_t milliseconds);      // so much time has gone by since then; not when `since` is a moment later than now
void network_skip_time(uint32_t milliseconds);            // it jumps ahead: for tests of what happens when nothing comes
// Where a name is, by the system. This one does wait, for seconds: only for a thread of its own. Names outside are not looked up before outside is allowed.
bool network_look_up(const char *name, uint32_t *host);
void network_rest(uint32_t milliseconds);                 // this thread does nothing for so long
