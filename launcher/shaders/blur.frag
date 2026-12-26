in vec2 uv;
out vec4 color;

uniform sampler2D picture;
uniform vec2 reach;

void main()
{
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int i = -6; i <= 6; i++) {
        float weight = exp(-float(i * i) / 14.0);
        sum += min(drawn(picture, uv + reach * float(i)).rgb, vec3(6.0)) * weight;
        weights += weight;
    }
    color = vec4(sum / weights, 1.0);
}
