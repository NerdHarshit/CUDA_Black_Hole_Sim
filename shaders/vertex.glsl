//#version 330 core

//layout(location=0) in vec2 aPos;

//void main(){
    //gl_Position = vec4(aPos,0.0,1.0);
//}

#version 330 core
layout (location = 0) in vec3 aPos;

out vec3 localPos; // Send the (x, y, z) coordinate to the Rasterizer

void main()
{
    gl_Position = vec4(aPos, 1.0);
    localPos = aPos; // The Rasterizer will smoothly interpolate (x, y) for every pixel!
}