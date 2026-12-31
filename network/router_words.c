#include "router_words.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// ---- NAT-PMP ----------------------------------------------------------------------------------------------------------------------------------------------------

enum { ASK_FOR_ADDRESS = 0, ASK_FOR_TCP = 2, IS_ANSWER = 128 };

static void put(uint8_t *to, uint32_t value, int size) {
    for (int i = size - 1; i >= 0; i--, value >>= 8)
        to[i] = (uint8_t)value;
}
static uint32_t take(const uint8_t *from, int size) {
    uint32_t value = 0;
    for (int i = 0; i < size; i++)
        value = value << 8 | from[i];
    return value;
}
static bool is_good(const uint8_t *bytes, uint8_t question) { return bytes[0] == 0 && bytes[1] == IS_ANSWER + question && take(bytes + 2, 2) == 0; }

void pmp_write_address(uint8_t to[PMP_ASK_ADDRESS]) { to[0] = 0, to[1] = ASK_FOR_ADDRESS; }
bool pmp_read_address(const uint8_t *bytes, int32_t size, uint32_t *host) {
    if (size != PMP_ANSWER_ADDRESS || !is_good(bytes, ASK_FOR_ADDRESS))
        return false;
    *host = take(bytes + 8, 4);
    return true;
}

void pmp_write_door(uint8_t to[PMP_ASK_DOOR], uint16_t inside, uint16_t outside, uint32_t seconds) {
    memset(to, 0, PMP_ASK_DOOR);
    to[1] = ASK_FOR_TCP;
    put(to + 4, inside, 2);
    put(to + 6, outside, 2);
    put(to + 8, seconds, 4);
}
bool pmp_read_door(const uint8_t *bytes, int32_t size, uint16_t inside, uint16_t *outside) {
    if (size != PMP_ANSWER_DOOR || !is_good(bytes, ASK_FOR_TCP) || take(bytes + 8, 2) != inside)
        return false;
    *outside = (uint16_t)take(bytes + 10, 2);
    return true;
}

// ---- UPnP -------------------------------------------------------------------------------------------------------------------------------------------------------

int32_t upnp_write_call(char *to, size_t room) {
    return snprintf(to, room, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n"
                              "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n");
}

// "http://1.2.3.4:80/page", or only "/page", which is at `here`. Only this computer that we are talking to counts, wherever the page says to go.
static bool read_place(const char *text, size_t size, Address here, Address *at, char path[UPNP_PATH]) {
    static const char WEB[] = "http://";
    char whole[UPNP_PATH + 40], with_door[40];
    if (size == 0 || size >= sizeof whole)
        return false;
    snprintf(whole, sizeof whole, "%.*s", (int)size, text);
    const char *start = whole;
    *at = here;
    if (strncasecmp(whole, WEB, sizeof WEB - 1) == 0) {
        const char *place = whole + sizeof WEB - 1;
        start = strchr(place, '/');
        size_t length = start ? (size_t)(start - place) : 0;
        if (length == 0 || length > 21)
            return false;
        snprintf(with_door, sizeof with_door, "%.*s%s", (int)length, place, memchr(place, ':', length) ? "" : ":80");
        int end = address_read(with_door, at);
        if (!end || with_door[end] || at->host != here.host)
            return false;
    }
    size_t letters = 0;
    while (start[letters] > ' ' && start[letters] <= '~')
        letters++;
    bool slash = start[0] == '/';
    if (start[letters] || letters + 2 > UPNP_PATH)
        return false;
    path[0] = '/';
    memcpy(path + !slash, start, letters + 1);
    return true;
}

bool upnp_read_call(const char *text, Address from, UpnpPlace *page) {
    static const char HEAD[] = "HTTP/1.1 200", PLACE[] = "LOCATION:";
    if (strncmp(text, HEAD, sizeof HEAD - 1) != 0)
        return false;
    for (const char *line = strchr(text, '\n'); line; line = strchr(line, '\n')) {
        line++;
        if (strncasecmp(line, PLACE, sizeof PLACE - 1) != 0)
            continue;
        line += sizeof PLACE - 1;
        line += strspn(line, " \t");
        page->kind[0] = '\0';
        return read_place(line, strcspn(line, " \t\r\n"), from, &page->at, page->path);
    }
    return false;
}

// What stands between <name> and </name>, before `end`; NULL when it is not there.
static const char *inside(const char *text, const char *end, const char *name, size_t *size) {
    char opens[48], closes[48];
    snprintf(opens, sizeof opens, "<%s>", name);
    snprintf(closes, sizeof closes, "</%s>", name);
    const char *start = strstr(text, opens);
    if (!start)
        return NULL;
    start += strlen(opens);
    const char *stop = strstr(start, closes);
    if (!stop || (end && stop > end))
        return NULL;
    *size = (size_t)(stop - start);
    return start;
}

bool upnp_read_page(const char *text, const UpnpPlace *page, UpnpPlace *control) {
    static const char *const kinds[] = {"urn:schemas-upnp-org:service:WANIPConnection:", "urn:schemas-upnp-org:service:WANPPPConnection:"};
    size_t size, length;
    for (const char *service = inside(text, NULL, "service", &size); service; service = inside(service + size, NULL, "service", &size)) {
        const char *end = service + size, *kind = inside(service, end, "serviceType", &length);
        for (int i = 0; kind && i < 2; i++) {
            size_t known = strlen(kinds[i]);
            if (length != known + 1 || strncmp(kind, kinds[i], known) != 0 || kind[known] < '1' || kind[known] > '9')
                continue;
            snprintf(control->kind, sizeof control->kind, "%.*s", (int)length, kind);
            const char *place = inside(service, end, "controlURL", &length);
            return place && read_place(place, length, page->at, &control->at, control->path);
        }
    }
    return false;
}

int32_t upnp_write_question(char *to, size_t room, const UpnpPlace *control, const char *what, const char *values) {
    char body[1024];
    int size = snprintf(body, sizeof body, "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                                           "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n",
                        what, control->kind, values, what);
    int whole = snprintf(to, room, "POST %s HTTP/1.0\r\nHost: %u.%u.%u.%u:%u\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%s#%s\"\r\nContent-Length: %d\r\n"
                                   "Connection: close\r\n\r\n%s",
                         control->path, control->at.host >> 24, control->at.host >> 16 & 255, control->at.host >> 8 & 255, control->at.host & 255, control->at.port,
                         control->kind, what, size, body);
    return size < (int)sizeof body && whole < (int)room ? whole : 0;
}

bool upnp_read_address(const char *text, uint32_t *host) {
    size_t size;
    char with_door[24];
    Address a;
    const char *found = inside(text, NULL, "NewExternalIPAddress", &size);
    if (!found || size > 15)
        return false;
    snprintf(with_door, sizeof with_door, "%.*s:1", (int)size, found);
    int end = address_read(with_door, &a);
    *host = a.host;
    return end && !with_door[end];
}

int32_t upnp_fault(const char *text) {
    size_t size;
    if (strncmp(text, "HTTP/1.", 7) != 0 || !text[7])
        return -1;
    if (strncmp(text + 8, " 200", 4) == 0)
        return 0;
    const char *number = inside(text, NULL, "errorCode", &size);
    int32_t fault = number && size < 6 ? (int32_t)strtol(number, NULL, 10) : 0;
    return fault > 0 ? fault : -1;
}
