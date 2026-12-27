in vec2 at, spot;
in vec4 paint;
flat in float how;
out vec4 color;

uniform sampler2D picture;
uniform vec4 clip;

void main()
{
    vec4 texel = how < 0.5 ? vec4(1.0) : how < 1.5 ? vec4(texture(picture, at).a) : texture(picture, at);
    color = vec4(texel.rgb * paint.rgb, texel.a) * paint.a;
    if (clip.y > clip.x)
        color *= smoothstep(clip.x, clip.x + clip.z, spot.y) * smoothstep(clip.y, clip.y - clip.w, spot.y);
}
