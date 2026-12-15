#version 440
// Media Inspector colour filters (brightness, contrast, saturation, hue, grayscale, sepia, invert)
// as one colour matrix, the same one the CPU path uses (ImageFx::colorMatrix).
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 r0;
    vec4 r1;
    vec4 r2;
};
layout(binding = 1) uniform sampler2D source;

void main() {
    vec4 c = texture(source, qt_TexCoord0);
    vec3 rgb = c.a > 0.0 ? c.rgb / c.a : vec3(0.0);
    vec3 o = vec3(dot(r0.xyz, rgb) + r0.w, dot(r1.xyz, rgb) + r1.w, dot(r2.xyz, rgb) + r2.w);
    fragColor = vec4(clamp(o, 0.0, 1.0) * c.a, c.a) * qt_Opacity;
}
