// What a mesh's program leaves out. One that cuts keeps the part of a triangle inside the drawing box, the others leave out the whole triangle.
bool is_left_out() {
    bool outside = (rules & CUT_BY_DOT) != 0u ? any(greaterThan(abs(clip.xyz), vec3(clip.w))) : outside_away_fog.x > 0.0;
    return outside || ((rules & BACK_HIDDEN) != 0u && !gl_FrontFacing);
}
