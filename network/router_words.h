// What a home's router is asked, and how its answers are read: "let whoever comes to this door of yours through to this computer". Routers know one of two ways to
// be asked. NAT-PMP is a few bytes. UPnP is web pages: a call to everybody in the home, a page that says what the router can do, and questions to it.
// This file writes and reads; router.c talks. A home has other devices than the router, so answers are looked at like any other's.
#pragma once

#include <stddef.h>

#include "sockets.h"

// ---- NAT-PMP ----
enum { PMP_DOOR = 5351, PMP_ASK_ADDRESS = 2, PMP_ASK_DOOR = 12, PMP_ANSWER_ADDRESS = 12, PMP_ANSWER_DOOR = 16 };
void pmp_write_address(uint8_t to[PMP_ASK_ADDRESS]);
bool pmp_read_address(const uint8_t *bytes, int32_t size, uint32_t *host);
void pmp_write_door(uint8_t to[PMP_ASK_DOOR], uint16_t inside, uint16_t outside, uint32_t seconds);          // 0 seconds: close it
bool pmp_read_door(const uint8_t *bytes, int32_t size, uint16_t inside, uint16_t *outside);

// ---- UPnP ----
enum { UPNP_DOOR = 1900, UPNP_PATH = 200, UPNP_KIND = 80 };
#define UPNP_EVERYBODY 0xEFFFFFFAu           // 239.255.255.250: all devices of the home that know UPnP
typedef struct UpnpPlace {
    Address at;
    char path[UPNP_PATH], kind[UPNP_KIND];   // of the page, or of the part of the router that opens doors, and what that part is called
} UpnpPlace;
int32_t upnp_write_call(char *to, size_t room);
bool upnp_read_call(const char *text, Address from, UpnpPlace *page);         // the page is only taken from the one who answered
bool upnp_read_page(const char *text, const UpnpPlace *page, UpnpPlace *control);
// A question to that part, with its heading: `what` is its name, `values` what stands in it.
int32_t upnp_write_question(char *to, size_t room, const UpnpPlace *control, const char *what, const char *values);
bool upnp_read_address(const char *text, uint32_t *host);
int32_t upnp_fault(const char *text);        // the router's number for why not; 0: it has done it; -1: no answer that can be understood
