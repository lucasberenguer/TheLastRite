#version 330

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
out vec4 finalColor;

void main()
{
    const vec2 size = vec2(2082.0, 640.0);
    const vec2 center = vec2(1786.0, 307.0);
    vec2 pixel = fragTexCoord * size;
    vec2 offset = pixel - center;
    vec4 original = texture(texture0, fragTexCoord);
    float edge = abs(offset.x) / 258.0 + abs(offset.y) / 272.0;
    float flip = 1.0 - smoothstep(.945, 1.0, edge);

    // Keep the gold ornaments anchored to the original frame.
    bool ornament = (pixel.y < 137.0 || pixel.y > 481.0) &&
                    abs(offset.x) < 57.0 && original.r > .47 &&
                    original.g > .29 && original.b < original.g * .85;
    if (flip <= 0.0 || ornament) {
        finalColor = original * fragColor;
        return;
    }

    vec4 reflected = texture(texture0, vec2(center.x - offset.x, pixel.y) / size);
    finalColor = mix(original, reflected, flip * reflected.a) * fragColor;
}
