#include "login_page.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { WORD = 200 };

static bool begins(const char *text, const char *word) {
    for (; *word; text++, word++)
        if (tolower((unsigned char)*text) != *word)              // `word` is in small letters
            return false;
    return true;
}

static const char *find(const char *from, const char *word) {
    for (; *from; from++)
        if (begins(from, word))
            return from;
    return NULL;
}

// The next tag of this name: a pointer behind the name. Comments are passed over, as nothing in them is shown.
static const char *next_tag(const char *from, const char *name) {
    while ((from = strchr(from, '<'))) {
        if (begins(from, "<!--")) {
            const char *end = strstr(from, "-->");
            if (!end)
                return NULL;
            from = end + 3;
            continue;
        }
        size_t length = strlen(name);
        if (begins(++from, name) && !isalnum((unsigned char)from[length]))
            return from + length;
    }
    return NULL;
}

// The value of an attribute of the tag at `tag`, with or without quotes
static bool attribute(const char *tag, const char *name, char to[WORD]) {
    size_t length = strlen(name), used = 0;
    while (*tag && *tag != '>') {
        while (isspace((unsigned char)*tag) || *tag == '/')
            tag++;
        bool is_it = begins(tag, name) && (tag[length] == '=' || isspace((unsigned char)tag[length]));
        while (*tag && *tag != '=' && *tag != '>' && !isspace((unsigned char)*tag))
            tag++;
        while (isspace((unsigned char)*tag))
            tag++;
        if (*tag != '=')
            continue;
        for (tag++; isspace((unsigned char)*tag); tag++)
            ;
        char quote = *tag == '"' || *tag == '\'' ? *tag++ : '\0';
        for (; *tag && (quote ? *tag != quote : !isspace((unsigned char)*tag) && *tag != '>'); tag++) {
            if (is_it && used + 1 < WORD)
                to[used++] = *tag;
            if (is_it && begins(tag, "&amp;"))
                tag += 4;
        }
        tag += quote && *tag;
        if (is_it) {
            to[used] = '\0';
            return used + 1 < WORD;
        }
    }
    return false;
}

bool page_path(const char *now, const char *address, char to[PAGE_PATH]) {
    const char *scheme = strstr(address, "://"), *place = scheme ? scheme + 3 : begins(address, "//") ? address + 2 : NULL;
    size_t folder = 0;
    if (place) {
        address = strchr(place, '/') ? strchr(place, '/') : "/";
    } else if (address[0] != '/') {
        const char *last = strrchr(now, '/');
        if (!address[0] || address[0] == '#' || strcspn(address, ":") < strcspn(address, "/?"))    // javascript:, mailto:
            return false;
        folder = last ? (size_t)(last - now) + 1 : 0;
    }
    size_t length = strcspn(address, "#");
    if (strpbrk(address, " \r\n\t") || folder + length >= PAGE_PATH)
        return false;
    snprintf(to, PAGE_PATH, "%.*s%.*s", (int)folder, now, (int)length, address);
    return true;
}

bool page_goes_on(const char *page, const char *now, char to[PAGE_PATH]) {
    static const struct { const char *tag, *where; } ways[] = {{"frame", "src"}, {"iframe", "src"}, {"a", "href"}, {"area", "href"}};
    char word[WORD];
    if (next_tag(page, "form"))
        return false;
    for (const char *tag = page; (tag = next_tag(tag, "meta"));)
        if (attribute(tag, "http-equiv", word) && begins(word, "refresh") && attribute(tag, "content", word)) {
            const char *address = find(word, "url=");
            if (!address)
                continue;
            address += 4 + (address[4] == '\'' || address[4] == '"');
            word[strcspn(word, "'\"") > (size_t)(address - word) ? strcspn(word, "'\"") : strlen(word)] = '\0';
            if (page_path(now, address, to))
                return true;
        }
    for (size_t i = 0; i < sizeof ways / sizeof *ways; i++)
        for (const char *tag = page; (tag = next_tag(tag, ways[i].tag));)
            if (attribute(tag, ways[i].where, word) && page_path(now, word, to) && strcmp(to, now) != 0)
                return true;
    return false;
}

bool page_add(char form[FORM_ROOM], const char *name, const char *value) {
    size_t used = strlen(form), names = strlen(name);
    if (used + names + 3 + 3 * strlen(value) >= FORM_ROOM)
        return false;
    used += (size_t)snprintf(form + used, FORM_ROOM - used, "%s%s=", used ? "&" : "", name);
    for (; *value; value++)
        used += (size_t)snprintf(form + used, FORM_ROOM - used, "%%%02X", (unsigned char)*value);
    return true;
}

// The field behind one of the comments that tell the console which is which
static bool field_behind(const char *page, const char *mark, char name[WORD]) {
    const char *from = strstr(page, mark), *tag = from ? next_tag(from + strlen(mark), "input") : NULL;
    return tag && attribute(tag, "name", name);
}

static bool is_submit(const char *tag) {
    char word[WORD];
    return attribute(tag, "type", word) && (begins(word, "submit") || begins(word, "image"));
}

// Whether this form has a field for a password, or a button to send it with
static bool has_input(const char *form, const char *end, bool (*wanted)(const char *tag)) {
    for (const char *tag = form; (tag = next_tag(tag, "input")) && tag < end;)
        if (wanted(tag))
            return true;
    return false;
}

static bool is_password(const char *tag) {
    char word[WORD];
    return attribute(tag, "type", word) && begins(word, "password");
}

static const char *end_of_form(const char *form) {
    const char *end = find(form, "</form");
    return end ? end : form + strlen(form);
}

// The first form with a field for a password, or the first without one that has a button. A page may have both: one takes an ID, the other who is known already.
static const char *find_form(const char *page, bool with_password) {
    for (const char *form = page; (form = next_tag(form, "form"));) {
        const char *end = end_of_form(form);
        bool has_password = has_input(form, end, is_password);
        if (has_password == with_password && (with_password || has_input(form, end, is_submit)))
            return form;
    }
    return NULL;
}

// What a browser sends by itself: the hidden fields, and the button that was pressed
static bool add_own_fields(const char *start, char form[FORM_ROOM]) {
    char name[WORD], word[WORD];
    const char *end = end_of_form(start);
    bool is_pressed = false;
    for (const char *tag = start; (tag = next_tag(tag, "input")) && tag < end;) {
        bool is_hidden = attribute(tag, "type", word) && begins(word, "hidden"), is_button = is_submit(tag) && !is_pressed;
        if (!is_hidden && !is_button)
            continue;
        is_pressed |= is_button;
        bool is_picture = is_button && begins(word, "image");
        if (!attribute(tag, "name", name) || !name[0])
            continue;
        if (is_picture) {                                       // it says where it was pressed
            size_t length = strlen(name);
            if (length + 3 > WORD)
                return false;
            memcpy(name + length, ".x", 3);
            if (!page_add(form, name, "1"))
                return false;
            name[length + 1] = 'y';
            if (!page_add(form, name, "1"))
                return false;
            continue;
        }
        if (!attribute(tag, "value", word))
            word[0] = '\0';
        if (!page_add(form, name, word))
            return false;
    }
    return true;
}

static bool begin_form(const char *start, const char *now, char to[PAGE_PATH], char form[FORM_ROOM]) {
    char word[WORD];
    form[0] = '\0';
    if (!attribute(start, "action", word) || !word[0])
        snprintf(word, sizeof word, "%s", now);
    return page_path(now, word, to) && add_own_fields(start, form);
}

bool page_asks_password(const char *page) { return find_form(page, true) != NULL; }

bool page_press(const char *page, const char *now, char to[PAGE_PATH], char form[FORM_ROOM]) {
    const char *start = find_form(page, false);
    return start && begin_form(start, now, to, form);
}

bool page_login(const char *page, const char *now, const char *id, const char *password, char to[PAGE_PATH], char form[FORM_ROOM]) {
    char word[WORD], name[WORD], id_name[WORD] = "", password_name[WORD] = "";
    const char *start = find_form(page, true);
    if (!start || !begin_form(start, now, to, form))
        return false;
    if (!field_behind(page, "<!--INPUT-ID-->", id_name) || !field_behind(page, "<!--INPUT-PWD-->", password_name)) {
        const char *end = end_of_form(start);
        id_name[0] = password_name[0] = '\0';
        for (const char *tag = start; (tag = next_tag(tag, "input")) && tag < end;) {
            if (!attribute(tag, "name", name))
                continue;
            if (!attribute(tag, "type", word))
                snprintf(word, sizeof word, "text");
            if (begins(word, "password") && !password_name[0])
                snprintf(password_name, sizeof password_name, "%s", name);
            else if (begins(word, "text") && !id_name[0])
                snprintf(id_name, sizeof id_name, "%s", name);
        }
    }
    return id_name[0] && password_name[0] && page_add(form, id_name, id) && page_add(form, password_name, password);
}

// The value of the next header of this name, behind `*from`, which goes on. NULL: there is no other before the page begins.
static const char *next_header(const char **from, const char *name) {
    while ((*from = strstr(*from, "\r\n")) && strncmp(*from, "\r\n\r\n", 4) != 0) {
        *from += 2;
        size_t length = strlen(name);
        if (begins(*from, name) && (*from)[length] == ':')
            return *from + length + 1 + strspn(*from + length + 1, " \t");
    }
    return NULL;
}

bool page_sent_away(const char *answer, const char *now, char to[PAGE_PATH]) {
    char address[WORD];
    const char *from = answer, *place;
    if (!begins(answer, "http/") || !strchr(answer, ' ') || strchr(answer, ' ')[1] != '3' || !(place = next_header(&from, "location")))
        return false;
    size_t length = strcspn(place, "\r\n");
    if (length >= sizeof address)
        return false;
    snprintf(address, sizeof address, "%.*s", (int)length, place);
    return page_path(now, address, to);
}

void page_cookies(const char *answer, char jar[COOKIES_ROOM]) {
    const char *from = answer, *cookie;
    while ((cookie = next_header(&from, "set-cookie"))) {
        size_t length = strcspn(cookie, ";\r\n"), name = strcspn(cookie, "=;\r\n");
        if (!name || name >= length)
            continue;
        for (char *old = jar; *old;) {                       // one of the same name is replaced
            size_t whole = strcspn(old, ";"), rest = whole + strspn(old + whole, "; ");
            if (strncmp(old, cookie, name + 1) == 0)
                memmove(old, old + rest, strlen(old + rest) + 1);
            else
                old += rest;
        }
        size_t used = strlen(jar);
        while (used && (jar[used - 1] == ' ' || jar[used - 1] == ';'))
            jar[--used] = '\0';
        if (used + length + 3 < COOKIES_ROOM)
            snprintf(jar + used, COOKIES_ROOM - used, "%s%.*s", used ? "; " : "", (int)length, cookie);
    }
}
