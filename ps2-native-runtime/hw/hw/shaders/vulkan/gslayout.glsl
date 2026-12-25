// The layout's part of a kernel's parameters block (the same nine ints as LayoutParams in vulkanmemory.cpp, in the same order).
// Included before the block; gsmemory.glsl's functions after the block, `mem` and `table`.

#define LAYOUT_PARAMS                                                                                                       \
    int unitsPerBlock;                                                                                                       \
    int unitShift;                                                                                                           \
    int unitBits;                                                                                                            \
    int pageWidth;                                                                                                           \
    int pageHeight;                                                                                                          \
    int pagesAcross;                                                                                                         \
    int pagesDown;                                                                                                           \
    int basePointer;                                                                                                         \
    int xorZ;
