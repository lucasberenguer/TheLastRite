#version 330

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 screenSize;
uniform int lightCount;
uniform vec4 lights[8];
uniform vec3 tints[8];
uniform vec2 ambientGrade;
uniform int shadowLightMask;
uniform int shadowCount;
uniform vec4 shadowStarts[7];
uniform vec3 shadowShapes[7];
uniform sampler2D groundTexture;
uniform int puddleCount;
uniform vec4 puddles[5];
uniform float waterTime, worldPixel;
out vec4 finalColor;

float projectedShadow(vec2 position, int lightIndex)
{
    float coverage = 0.0;
    for (int i = 0; i < shadowCount; i++) {
        if (int(shadowShapes[i].z) != lightIndex) continue;
        vec2 delta = position - shadowStarts[i].xy;
        vec2 axis = shadowStarts[i].zw;
        vec2 shape = shadowShapes[i].xy;
        float along = dot(delta, axis);
        if (along < 0.0 || along >= shape.x) continue;
        float across = abs(dot(delta, vec2(-axis.y, axis.x)));
        float progress = along / shape.x;
        float width = shape.y * (1.0 + .32 * progress);
        float fadeIn = smoothstep(0.0, min(shape.x * .24, shape.y * .42), along);
        float fadeOut = 1.0 - smoothstep(.48, 1.0, progress);
        float edge = 1.0 - smoothstep(width * (.86 - .43 * progress), width, across);
        coverage = max(coverage, fadeIn * fadeOut * edge);
    }
    return coverage;
}

vec3 wetGround(vec2 position, vec3 scene)
{
    for (int i = 0; i < puddleCount; i++) {
        vec4 pool = puddles[i];
        vec2 offset = position - pool.xy;
        if (any(greaterThan(abs(offset), pool.zw * 1.24))) continue;
        float pixel = max(worldPixel * 2.0, 1.0);
        vec2 cell = (floor(offset / pixel) + .5) * pixel;
        vec2 local = cell / pool.zw;
        float edge = length(local) + .095*sin(local.x*9.0 + float(i)*2.2)
                                   + .056*cos(local.y*8.0 - local.x*5.0);
        if (edge > 1.17) continue;

        // Keep actors, effects and foreground art drawn above the ground.
        vec3 ground = texture(groundTexture, fragTexCoord).rgb;
        float uncovered = 1.0 - smoothstep(.027, .125, length(scene - ground));
        float row = cell.y / pixel;
        float phase = row*.62 - waterTime*2.8 + float(i)*2.1;
        float horizontal = floor(.76*sin(phase) + .45*sin(phase*.47) + .5) * pixel;
        float shore = clamp(local.y + .80, 0.0, 2.0) * pool.w;
        vec2 mirror = vec2(cell.x + horizontal, -pool.w*.80 - shore*2.45);
        vec2 samplePoint = clamp((pool.xy + mirror) / screenSize, vec2(0.0), vec2(1.0));
        vec3 reflected = texture(texture0, vec2(samplePoint.x, 1.0-samplePoint.y)).rgb;
        vec3 water = reflected * vec3(.47,.68,.70) + vec3(.039,.073,.076);
        float glint = smoothstep(.91,1.0,sin(phase+local.x*3.0)) * .038;
        water += vec3(.71,.85,.79) * glint;
        float rim = smoothstep(.87,.98,edge) * (1.0-smoothstep(.99,1.07,edge));
        vec3 color = mix(scene*.68, water, 1.0-smoothstep(.91,1.04,edge));
        color += vec3(.10,.13,.11) * rim * (.70-.30*local.y);
        return mix(scene,color,uncovered*(1.0-smoothstep(1.04,1.17,edge))*.92);
    }
    return scene;
}

void main()
{
    vec4 scene = texture(texture0, fragTexCoord);
    vec2 position = vec2(fragTexCoord.x, 1.0 - fragTexCoord.y) * screenSize;
    scene.rgb = wetGround(position, scene.rgb);
    float luma = dot(scene.rgb, vec3(.2126, .7152, .0722));
    float grade = 1.0 - smoothstep(.24, .68, luma);
    vec3 ambient = mix(scene.rgb, vec3(luma), ambientGrade.x * grade) * (1.0 - ambientGrade.y * grade);
    float light = 0.0;
    float shadowShade = 0.0;
    vec3 emission = vec3(0.0);
    for (int i = 0; i < lightCount; i++) {
        vec2 delta = (position - lights[i].xy) * vec2(1.0, 1.18);
        float falloff = 1.0 - smoothstep(0.0, lights[i].z, length(delta));
        float strength = lights[i].w * falloff;
        if ((shadowLightMask & (1 << i)) != 0 && strength > .004) {
            float coverage = projectedShadow(position, i);
            shadowShade += coverage * strength * .27;
            strength *= 1.0 - .92 * coverage;
        }
        light += strength;
        emission += tints[i] * strength;
    }
    emission *= .85 / max(light, .85);
    float surface = smoothstep(0.0, .18, max(scene.r, max(scene.g, scene.b)));
    vec3 lit = ambient * (1.0 - min(shadowShade, .22)) + (1.0 - ambient) * emission * surface * .55;
    // The world already includes its background and every translucent layer.
    finalColor = vec4(clamp(lit, 0.0, 1.0), 1.0);
}
