#version 330 core

in vec2 TexCoord;

out vec4 FragColor;

void main(){
    float r = TexCoord.x;
    float g = TexCoord.y;
    float b = 0.5+ 0.5* sin(TexCoord.x * 20.0);

    FragColor = vec4(r,g,b,1.0);
}