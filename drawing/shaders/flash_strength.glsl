// Falls with the square of the distance, as light does: half of the game's full strength at 3/7 of the range, a tenth at the range. The game has a flash fade out over
// its steps by a shorter reach.
float strength_of_flash(float away, float range, float reach) {
    float near = away * 7.0 / range;
    return 5.0 / (1.0 + near * near) * min(reach * 7.0 / (3.0 * range), 1.0);
}
