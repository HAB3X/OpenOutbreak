// The lights of one mesh, at one place of it. Constants must be there already (mesh_constants.glsl), and one_over.glsl.
const float FULL = 128.0;

// How much of light n reaches a place; weakened is how much of a near light is left at this distance.
float light_on(int n, bool near_light, vec3 place, vec3 facing, out float weakened) {
    vec3 to_light = vec3(light[0][n], light[1][n], light[2][n]);
    weakened = 1.0;
    if (near_light) {
        to_light -= place;
        float part = one_over(sqrt(dot(to_light, to_light)));
        to_light *= part;
        weakened = min(reach[n] * part, 1.0);
    }
    return max(dot(to_light, facing), 0.0);
}

// More than FULL where they are strong.
vec3 sum_of_lights(vec3 place, vec3 facing, bool with_near) {
    vec3 sum = vec3(0.0);
    for (int n = 0; n < 3; n++) {
        float weakened, amount = light_on(n, with_near && n > 0, place, facing, weakened);
        sum += min(material.rgb * light_colour[n].rgb * FULL, FULL) * amount * weakened;
        if (with_near)
            sum += min(material_ambient.rgb * light_ambient[n].rgb, FULL) * weakened;
    }
    return sum;
}

vec3 light_everywhere(bool with_near) {
    return min(material_ambient.rgb * (with_near ? ambient.rgb : light_ambient[0].rgb + ambient.rgb), FULL);
}

vec3 far_and_near_lights(vec3 place, vec3 facing, bool with_near) {
    return min(sum_of_lights(place, facing, with_near) + light_everywhere(with_near), FULL);
}
