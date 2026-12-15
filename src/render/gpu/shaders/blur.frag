#version 440
// One pass of a separable Gaussian blur (run once across, once down). The layer is screen-sized:
// inside it a fitted picture still fades at its own edges (the space around it is transparent),
// while the screen edges repeat the edge pixels, as the CPU blur (ImageFx::blur) does.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 dir;      // one output pixel in texture coordinates, along the blur direction
    float sigma;   // standard deviation in output pixels (the CSS blur radius)
};
layout(binding = 1) uniform sampler2D source;

void main() {
    const int N = 24;
    float s = max(sigma, 0.5);
    float stepPx = max(1.0, 3.0 * s / float(N));
    vec4 acc = vec4(0.0);
    float wsum = 0.0;
    for (int i = -N; i <= N; ++i) {
        float x = float(i) * stepPx;
        float w = exp(-0.5 * x * x / (s * s));
        acc += texture(source, clamp(qt_TexCoord0 + dir * x, 0.0, 1.0)) * w;
        wsum += w;
    }
    fragColor = acc / wsum * qt_Opacity;
}
