// The hardware renderer's records of the CPU's rectangle writes into pages the GPU held newer (hwgs.cpp, HwGs::partialWrites_):
// one record a rectangle, kept until its pages' merge into memory's copy is done or not needed and local memory no longer has the
// rectangle right.
//
// A game that uploads the same picture again every frame (File 1's status screen, pause menu and results screen do) made a new
// record each time. Its pages wait to be merged until the GPU needs them from memory's copy, which a picture shown only from local
// memory may never be, so the records were never let go: 37,000 after a minute of the status screen, every one looked through for
// each block of each later upload. The render thread's time went up by a few milliseconds every second until the game drew two
// pictures a second, and the results screen of a death stood like that until it was closed.
//
// A new record now takes the place of the older ones it covers (the same layout, its rectangle inside the new one). Nothing is lost:
// a merge copies the rectangle from local memory as it is when the merge is made, so the new rectangle's merge puts in everything the
// older ones would have, and their pages and still-valid pages are carried over to it.
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace NativeGraphics
{
namespace PartialWrites
{
// Whether `inner` is a rectangle of the same layout (format, base, width) inside `outer`'s
template <class Write>
bool Covers(const Write& outer, const Write& inner)
{
    return outer.psm == inner.psm && outer.bp == inner.bp && outer.bw == inner.bw && outer.rect.left <= inner.rect.left &&
           outer.rect.top <= inner.rect.top && outer.rect.right >= inner.rect.right && outer.rect.bottom >= inner.rect.bottom;
}

// Takes out of `writes` the records `incoming` covers, their pages waiting for a merge and their valid pages carried over to it.
// Returns how many were taken out.
template <class Write>
std::size_t FoldCovered(std::vector<Write>& writes, Write& incoming)
{
    const std::size_t before = writes.size();
    writes.erase(std::remove_if(writes.begin(), writes.end(),
                                [&incoming](const Write& w)
                                {
                                    if (!Covers(incoming, w))
                                    {
                                        return false;
                                    }
                                    incoming.pages |= w.pages;
                                    incoming.valid |= w.valid;
                                    return true;
                                }),
                 writes.end());
    return before - writes.size();
}

// The records of no use any more: nothing of theirs waits for a merge, and local memory no longer has their rectangle right
template <class Write>
void Drop(std::vector<Write>& writes)
{
    writes.erase(std::remove_if(writes.begin(), writes.end(), [](const Write& w) { return w.pages.none() && w.valid.none(); }),
                 writes.end());
}
}
}
