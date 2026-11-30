#version 330 core

in vec2 TexCoord;

out vec4 FragColor;

uniform sampler2D screenTexture;
uniform bool horizontal;

void main()
{
    vec2 texelSize = 1.0 / vec2(textureSize(screenTexture, 0));

    float weights[5] = float[](
        0.227027,
        0.1945946,
        0.1216216,
        0.054054,
        0.016216
    );

    vec3 result = texture(screenTexture, TexCoord).rgb
                  * weights[0];

    for(int i = 1; i < 5; i++)
    {
        vec2 offset;

        if(horizontal)
            offset = vec2(texelSize.x * i, 0.0);
        else
            offset = vec2(0.0, texelSize.y * i);

        result += texture(
            screenTexture,
            TexCoord + offset
        ).rgb * weights[i];

        result += texture(
            screenTexture,
            TexCoord - offset
        ).rgb * weights[i];
    }

    FragColor = vec4(result, 1.0);
}