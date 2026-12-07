#version 440
// Frosted panel: continuous-corner rounded rect with fill, lit inner rim,
// dark hairline and an outside-only shadow, all in a single quad.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float inset;     // shadow room around the panel
    float shadow;    // shadow opacity
    vec2 size;       // quad size including inset
    vec2 tail;       // tail centre in quad coordinates
    float tailSize;  // 0 = no tail
    float px;        // one device pixel in item units
    vec4 fill;       // straight alpha
    vec4 rim;
    vec4 hairline;
};

float box(vec2 p, vec2 h, float r)
{
    vec2 q = abs(p) - h + r;
    vec2 m = max(q, 0.0);
    const float n = 2.4; // >2 gives Apple-style continuous corners
    float corner = pow(pow(m.x, n) + pow(m.y, n), 1.0 / n);
    return corner + min(max(q.x, q.y), 0.0) - r;
}

float panel(vec2 p)
{
    float d = box(p, size * 0.5 - inset, radius);
    if (tailSize > 0.0) {
        vec2 t = abs(p - (tail - size * 0.5));
        d = min(d, (t.x + t.y - tailSize) * 0.70711);
    }
    return d;
}

vec4 over(vec4 top, vec4 under) { return top + under * (1.0 - top.a); }

void main()
{
    vec2 p = qt_TexCoord0 * size - size * 0.5;
    float d = panel(p);
    float aa = px * 0.5;
    float inside = 1.0 - smoothstep(-aa, aa, d);

    float sd = max(box(p - vec2(0.0, inset * 0.18), size * 0.5 - inset, radius), 0.0);
    float s = shadow * exp(-4.5 * sd * sd / max(inset * inset * 0.45, 1.0)) * (1.0 - inside);
    s *= smoothstep(0.0, inset * 0.25 + 0.001, min(size.y * 0.5 - abs(p.y), size.x * 0.5 - abs(p.x)));
    vec4 c = vec4(0.0, 0.0, 0.0, s);

    // Hairline just outside, rim just inside; the rim is brightest along the top.
    float line = (1.0 - smoothstep(aa, aa + px, d)) * (1.0 - inside);
    c = over(vec4(hairline.rgb, 1.0) * hairline.a * line, c);
    c = over(vec4(fill.rgb, 1.0) * fill.a * inside, c);
    float edge = inside * smoothstep(-px - aa, -px + aa, d);
    float lit = mix(1.0, 0.55, clamp(p.y / size.y + 0.5, 0.0, 1.0));
    c = over(vec4(rim.rgb, 1.0) * rim.a * lit * edge, c);
    fragColor = c * qt_Opacity;
}
