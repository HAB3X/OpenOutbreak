#!/usr/bin/env python3
"""Leon's line for each of Kevin's: the table src/leon.cpp plays his voice by (HisLineFor), made from Kevin's lines' words.

    re4_leon_voice_map.py       Kevin's 1000 lines (File 1's vo00100.afs, adxsnd.afs's: the game's voice partition 5) read
                                with Whisper (pip install openai-whisper; its base.en model), then src/leon.cpp's table

Each of Kevin's lines goes to the one of Leon's (re4_leon.LINES, in its order) that means about the same, by its words (pick):
his grunts and breaths (no words) Leon's grunts, "wait"/"hold on" his "Wait.", "go"/"come on" his "Follow me.", a yes his
"Got it." and the like, a no his "Whatever that means.", a question his "What are you talking about?", and so on. Whisper's
"you" for a line without words is its usual guess at a grunt or silence.
"""
import re
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import bh_adx  # noqa: E402
import bh_archive as archive  # noqa: E402

# re4_leon.LINES' names, in its order
LINES = ["GotIt", "Understood", "LoudAndClear", "Yeah", "FillMeIn", "Interesting", "Great", "OnMyWay", "JustMyLuck",
         "WhatAreYouTalkingAbout", "StoryOfMyLife", "RatherNotHearIt", "WhateverThatMeans", "Wait", "FollowMe", "Ha", "Ugh"]
# what Kevin says, by words or phrases at a word's start; pick tries them in its order
BATTLE = ("taste this", "take it", "go to hell", "die", "rock and roll", "you want more", "back off", "adios", "my turn",
          "squeezed", "kill first", "kickin")
ON_MY_WAY = ("we have to go", "get going", "i'm coming", "be there soon", "on my way", "let's go", "let's hurry", "let's move")
WAIT = ("wait", "hold on", "hang on", "stop", "don't come", "be quiet", "hide", "brace", "give me a minute", "watch out",
        "dodge", "lie down", "look")
FOLLOW = ("go", "come on", "come here", "follow", "this way", "hurry", "move", "bring", "take him", "take her", "jump",
          "climb", "push", "open it", "close it", "get out", "ahead", "behind", "left", "over there", "break it", "do it",
          "shoot")
GREAT = ("thank", "great", "perfect", "excellent", "good", "not bad", "teamwork", "right on", "looks good", "nice",
         "better than nothing", "helps", "more like it")
INTERESTING = ("found", "information", "something", "strange", "this is it", "noticed", "came across", "this must be",
               "piece", "how about this")
LUCK = ("shit", "damn", "screwed", "sucks", "blows", "luck", "poisoned", "bleeding", "failed", "no time", "wasting",
        "christ", "hell", "bullshit", "why now")
STORY = ("feel", "survive", "flesh wound", "could be better", "i'm fine", "i'm not", "worry", "gets better", "rough",
         "last one", "no choice", "be careful")
FILL_ME_IN = ("what happened", "what's going on", "find anything", "progress", "anything", "story", "how's it going",
              "what's up", "what's wrong", "did you", "got anything", "need anybody", "where have you been")
YES = ("yes", "yeah", "yep", "uh huh", "uh-huh", "right", "roger", "affirmative", "got it", "sure", "agree", "think so",
       "okay", "i guess", "no shit", "know that", "that's right", "fine by me")
NO = ("no", "never", "nah", "negative", "don't know", "no idea", "not sure", "disagree", "don't think", "who knows",
      "maybe", "whatever", "nothing", "not yet", "not really", "doubt", "nope", "don't care", "wrong", "sorry")
QUESTION = ("what", "huh", "hmm", "where", "who", "which", "why", "how")
CALLING = ("help", "anyone", "anybody", "somebody", "someone", "hey", "hello", "excuse", "listen", "hi", "mark", "jim",
           "george", "david", "alyssa", "alissa", "elissa", "yoko", "cindy", "you")


def _has(said, words):
    return any(re.search(r"(^|[^a-z])" + re.escape(w), said) for w in words)


def pick(i, said, speech):
    """the name of Leon's line for Kevin's line number `i`, which Whisper heard as `said` (lower case, its edges'
    punctuation off), sure it's speech by `speech`"""
    if speech < 0.5 or said in ("you", "") or not re.search("[a-z]", said):
        return "Ugh" if i % 3 else "Ha"
    if said in ("ha", "aha", "hup", "whoosh", "mmmm", "ah", "uh", "up", "ahem"):
        return "Ha" if "ha" in said else "Ugh"
    for words, line in ((BATTLE, "Ha"), (ON_MY_WAY, "OnMyWay"), (WAIT, "Wait"), (FOLLOW, "FollowMe")):
        if _has(said, words):
            return line
    if said in ("right", "up", "down", "there", "here"):
        return "FollowMe"
    for words, line in ((GREAT, "Great"), (INTERESTING, "Interesting"), (LUCK, "JustMyLuck"), (STORY, "StoryOfMyLife"),
                        (FILL_ME_IN, "FillMeIn")):
        if _has(said, words):
            return line
    if _has(said, YES):
        return ["GotIt", "Understood", "Yeah", "LoudAndClear"][i % 4]
    if _has(said, NO):
        return ["WhateverThatMeans", "RatherNotHearIt"][i % 2]
    if _has(said, QUESTION):
        return "WhatAreYouTalkingAbout"
    if _has(said, CALLING):
        return "Wait"
    return ["GotIt", "StoryOfMyLife"][i % 2]


def heard():
    """[(what Whisper heard Kevin's line say, lower case and its edges' punctuation off; how sure it is it's speech)]"""
    import whisper

    model = whisper.load_model("base.en")
    voices = dict(archive.Archive("file1").open("/NETBIO01.DAT").members())["adxsnd.afs"]
    out = []
    for _, node in dict(voices.members())["vo00100.afs"].members():
        rate, pcm = bh_adx.decode(node.read())
        x = pcm[0].astype(np.float32) / 32768
        y = np.interp(np.arange(0, len(x) / rate, 1 / 16000), np.arange(len(x)) / rate, x).astype(np.float32)
        r = model.transcribe(whisper.pad_or_trim(y), fp16=False, language="en", condition_on_previous_text=False)
        speech = max((1 - s["no_speech_prob"]) for s in r["segments"]) if r["segments"] else 0
        out.append((r["text"].lower().strip().strip(" .!?,"), speech))
    return out


def table(lines):
    """src/leon.cpp's HisLineFor: a letter a line of Kevin's ('A' Leon's first line)"""
    return "".join(chr(ord("A") + LINES.index(pick(i, said, speech))) for i, (said, speech) in enumerate(lines))


def main():
    made = table(heard())
    print("\n".join(f'    "{made[k:k + 100]}"' for k in range(0, len(made), 100)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
