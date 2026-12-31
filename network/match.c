#include "match.h"
#include "room_facts.h"
#include "the_game.h"

#include <stdio.h>
#include <string.h>

static MatchSettings settings, prepared;
static bool is_prepared;
static MatchState state;
static const char *failure = "";
static Line *line;
static Gate gate;

// The game goes to its files and tables with these as they are: the scenarios that the pages have, its four levels and eight characters.
bool match_is_sound(const MatchSettings *m) {
    bool known = false;
    for (int32_t i = 0; i < scenario_count(); i++)
        known |= m->scenario == scenario_number(i);
    return known && m->file == 1 && m->difficulty >= 0 && m->difficulty < 4 && m->character >= 0 && m->character < 8 && m->players >= 2 &&
           m->players <= MOST_PLAYERS && m->me >= 0 && m->me < m->players && rules_are_sound(m->rules);
}

bool match_read(const char *text, MatchSettings *out) {
    MatchSettings m = {0};
    int start = address_read(text, &m.at), end = 0;
    if (!start || sscanf(text + start, ",%8[0-9],%d,%d,%d,%d,%d,%d%n", m.code, &m.me, &m.players, &m.scenario, &m.file, &m.difficulty, &m.character,
                         &end) != 7 || text[start + end])
        return false;
    if (strlen(m.code) != CODE_DIGITS || !match_is_sound(&m))
        return false;
    *out = m;
    return true;
}

void match_prepare(const MatchSettings *wanted) {
    prepared = *wanted;
    is_prepared = true;
}

bool match_begin_prepared(void) {
    if (!is_prepared)
        return false;
    is_prepared = false;
    match_begin(&prepared);
    return true;
}

void match_begin(const MatchSettings *wanted) {
    match_end();
    if (!match_is_sound(wanted))
        return;
    settings = *wanted;
    line = line_open(settings.at);
    state = line ? MATCH_JOINING : MATCH_FAILED;
    failure = line ? "" : "the line could not even be begun";
}

MatchState match_look(void) {
    if (state != MATCH_JOINING)
        return state;
    uint8_t question[QUESTION_SIZE], answer[ANSWER_SIZE];
    uint16_t number;
    LineReport report = line_look(line);
    if (report.waiting >= QUESTION_SIZE) {
        line_receive(line, question, sizeof question);
        if (read_question(question, &number)) {
            write_answer(answer, number, settings.code);
            if (line_send(line, answer, sizeof answer)) {
                gate_open(&gate, line, settings.me, settings.players);
                return state = MATCH_READY;
            }
        }
        state = MATCH_FAILED;
        failure = "what answers there is no match";
    } else if (report.state == LINE_BROKEN || report.state == LINE_ENDED) {
        state = MATCH_FAILED;
        failure = report.state == LINE_ENDED ? "it was hung up on us" : "nobody answered";
    }
    return state;
}

bool match_is_on(void) { return is_prepared || state != MATCH_NONE; }
const char *match_failure(void) { return failure; }

const MatchSettings *match_settings(void) { return &settings; }
Gate *match_gate(void) { return state == MATCH_READY ? &gate : NULL; }

void match_end(void) {
    line_close(line);
    line = NULL;
    state = MATCH_NONE;
}
