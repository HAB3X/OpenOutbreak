/* Where malloc gets its memory, as the original has it but without its switching off of interrupts, which a PC has not. */
extern char *D_001EC2B4;   /* the end of what malloc has so far; it starts after the game's last program */
char *EndOfHeap(void);

void *sbrk(int more) {
    char *before = D_001EC2B4;

    if (EndOfHeap() < before + more) {
        return (void *)-1;
    }
    D_001EC2B4 = before + more;
    return before;
}

/* The form malloc itself calls. The first argument is the C library's record for a thread, used only for error numbers. */
void *_sbrk_r(void *thread, int more) {
    return sbrk(more);
}
