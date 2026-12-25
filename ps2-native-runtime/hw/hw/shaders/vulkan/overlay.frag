#version 450
// The PC menus' overlay shader (overlaygl.cpp's FragmentSource and overlaymetal.mm's, in GLSL 450 for Vulkan): a draw's mode picks
// what it paints (a rounded box, glyphs, the options' backdrop, an image, a PlayStation button, the fruit). The draw's constants
// are the push constants, in OverlayUniforms' layout (overlaydevice.h); each is a name of the OpenGL program's uniforms.

layout(set = 0, binding = 0) uniform sampler2D atlas;
layout(push_constant) uniform Push
{
    vec4 rect;
    vec4 fillTop;
    vec4 fillBottom;
    vec4 borderColour;
    vec4 tint;
    vec2 viewport;
    vec2 offset;
    float radius;
    float border;
    float blur;
    float scale;
    float time;
    int mode;
    int pad0;
    int pad1;
} u;
#define rect u.rect
#define fillTop u.fillTop
#define fillBottom u.fillBottom
#define borderColour u.borderColour
#define tint u.tint
#define offset u.offset
#define radius u.radius
#define border u.border
#define blur u.blur
#define scale u.scale
#define time u.time
#define mode u.mode

layout(location = 0) in vec2 pixel;
layout(location = 1) in vec2 texel;
layout(location = 0) out vec4 colour;

float RoundBox(vec2 p, vec2 halfSize, float r)
{
    vec2 q = abs(p) - halfSize + vec2(r);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

vec4 Over(vec4 under, vec3 c, float a)
{
    return vec4(mix(under.rgb, c, a), under.a);
}

// The distance (in the spiral's own units) to an arm r = a + b * theta, theta from 0 to its end, its phase
float ArmDistance(float r, float angle, float a, float b, float phase, float end)
{
    const float tau = 6.28318530718;
    float base = mod(angle - phase, tau);
    float best = 1e9;
    for (int k = 0; k < 4; k++)
    {
        float theta = base + tau * float(k);
        if (theta <= end)
        {
            best = min(best, abs(r - (a + b * theta)));
        }
    }

    return best;
}

void main()
{
    if (mode == 0)
    {
        // A rounded box: its fill (a vertical gradient), its border, an edge softened by blur (a shadow)
        vec2 centre = rect.xy + rect.zw * 0.5;
        float d = RoundBox(pixel - centre, rect.zw * 0.5, radius);
        float t = clamp((pixel.y - rect.y) / max(rect.w, 1.0), 0.0, 1.0);
        vec4 fill = fillBottom.a < 0.0 ? fillTop : mix(fillTop, fillBottom, t);
        if (blur > 0.0)
        {
            float a = 1.0 - smoothstep(-blur, blur, d);
            colour = vec4(fill.rgb, fill.a * a);
            return;
        }

        float coverage = clamp(0.5 - d, 0.0, 1.0);
        vec4 c = fill;
        if (border > 0.0)
        {
            float edge = clamp(d + border + 0.5, 0.0, 1.0);
            c = mix(fill, borderColour, edge);
        }

        colour = vec4(c.rgb, c.a * coverage);
    }
    else if (mode == 1)
    {
        colour = vec4(tint.rgb, tint.a * texture(atlas, texel).r);
    }
    else if (mode == 2)
    {
        // The options' backdrop in the reference space
        vec2 q = (pixel - offset) / scale;
        vec2 direction = normalize(vec2(1.0, 1.0));
        float lengthAlong = 1280.0 * 0.70710678 + 720.0 * 0.70710678;
        float g = clamp(dot(q - vec2(640.0, 360.0), direction) / lengthAlong + 0.5, 0.0, 1.0);
        vec3 c0 = vec3(14.0, 95.0, 184.0) / 255.0;
        vec3 c1 = vec3(10.0, 59.0, 122.0) / 255.0;
        vec3 c2 = vec3(7.0, 31.0, 69.0) / 255.0;
        vec3 base = g < 0.55 ? mix(c0, c1, g / 0.55) : mix(c1, c2, (g - 0.55) / 0.45);
        vec4 c = vec4(base, 1.0);
        // The ring target (bands of 70)
        float ringDistance = length(q - vec2(100.0, 460.0));
        if (ringDistance < 320.0)
        {
            bool light = mod(floor(ringDistance / 70.0), 2.0) < 1.0;
            vec3 band = light ? vec3(232.0, 238.0, 246.0) / 255.0 : vec3(22.0, 118.0, 210.0) / 255.0;
            float edge = clamp(320.0 - ringDistance, 0.0, 1.0);
            c = Over(c, band, 0.18 * edge);
        }

        // The spiral: the svg's 1000 units over 1300 reference pixels, its middle at (270, 350), turning a turn in 90 seconds
        vec2 s = (q - vec2(270.0, 350.0)) / 1.3;
        float r = length(s);
        float angle = atan(s.y, s.x) - time * 6.28318530718 / 90.0;
        float pixelInSvg = 1.0 / (scale * 1.3);
        float end = 2.2 * 6.28318530718;
        float white = min(ArmDistance(r, angle, 10.0, 35.4475, 0.0, end), ArmDistance(r, angle, 10.0, 35.4475, 3.14159265, end));
        float whiteCover = clamp((35.0 - white) / pixelInSvg + 0.5, 0.0, 1.0) * step(r, 520.0);
        c = Over(c, vec3(1.0), 0.18 * 0.7 * whiteCover);
        float blue = min(ArmDistance(r, angle, 9.854, 35.4477, 0.4456, end), ArmDistance(r, angle, 9.854, 35.4477, 3.5872, end));
        float blueCover = clamp((11.0 - blue) / pixelInSvg + 0.5, 0.0, 1.0) * step(r, 520.0);
        c = Over(c, vec3(159.0, 182.0, 216.0) / 255.0, 0.25 * 0.7 * blueCover);
        colour = c;
    }
    else if (mode == 3)
    {
        vec4 t = texture(atlas, texel);
        colour = vec4(t.rgb, t.a * tint.a);
    }
    else if (mode == 5)
    {
        // A PlayStation face button: a dark round button, its shape in its colour (radius: 0 cross, 1 circle, 2 square, 3 triangle)
        vec2 p = (texel - vec2(0.5)) * 2.0;
        float d = length(p);
        float aa = 2.0 / max(fwidth(p.x) * 100.0, 1.0);
        float button = clamp((0.96 - d) / fwidth(d), 0.0, 1.0);
        vec3 c = mix(vec3(0.07, 0.08, 0.12), vec3(0.18, 0.20, 0.26), clamp(0.6 - p.y * 0.5, 0.0, 1.0));
        int shape = int(radius + 0.5);
        float stroke;
        vec3 ink;
        if (shape == 0)
        {
            vec2 q = abs(p);
            stroke = min(abs(q.x - q.y), 1e9) * 0.7071 - 0.09;
            stroke = max(stroke, max(q.x, q.y) - 0.48);
            ink = vec3(0.49, 0.71, 0.95);
        }
        else if (shape == 1)
        {
            stroke = abs(d - 0.42) - 0.09;
            ink = vec3(1.0, 0.40, 0.42);
        }
        else if (shape == 2)
        {
            vec2 q = abs(p);
            stroke = abs(max(q.x, q.y) - 0.38) - 0.08;
            ink = vec3(0.98, 0.55, 0.85);
        }
        else
        {
            vec2 q = vec2(abs(p.x), p.y + 0.08);
            float tri = max(q.x * 0.866 + q.y * 0.5, -q.y) - 0.27;
            stroke = abs(tri) - 0.08;
            ink = vec3(0.30, 0.86, 0.70);
        }

        float inkCover = clamp(-stroke / fwidth(stroke), 0.0, 1.0);
        c = mix(c, ink, inkCover);
        colour = vec4(c, button * tint.a);
    }
    else
    {
        // A fruit drawn when there's no art: an orange ball, its dark edge and a shine
        vec2 p = (texel - vec2(0.5)) * 2.0;
        float d = length(p);
        float edge = clamp((1.0 - d) * 24.0, 0.0, 1.0);
        vec3 orange = mix(vec3(1.0, 0.72, 0.25), vec3(0.85, 0.32, 0.02), clamp(length(p - vec2(-0.35, -0.35)) * 0.8, 0.0, 1.0));
        vec3 c = mix(vec3(0.23, 0.07, 0.0), orange, clamp((0.88 - d) * 24.0, 0.0, 1.0));
        float shine = clamp((0.22 - length(p - vec2(-0.35, -0.4))) * 20.0, 0.0, 1.0);
        c = mix(c, vec3(1.0), shine * 0.8);
        colour = vec4(c, edge * tint.a);
    }
}
