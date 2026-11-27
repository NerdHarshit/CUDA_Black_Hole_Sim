//#version 330 core

//out vec4 FragColor;

//void main(){
    //FragColor = vec4(0.1,0.7,1.0,1.0);
//}

#version 330 core
out vec4 FragColor;
in vec3 localPos;

void main()
{
    // 1. Define your 3 colors
    vec3 color1 = vec3(101, 92, 209)/255.0; // Purple
    vec3 color2 = vec3(223, 45, 207)/255.0; //pink
    vec3 color3 = vec3(247,188, 111)/255.0; //yellow

    // Normalize Y from [-0.5, 0.5] to [0.0, 1.0] across the triangle
    float t = clamp(localPos.y + 0.5, 0.0, 1.0);

    // 2. Define two separate gradient factors (0.0 to 1.0)
    // First half of the gradient: runs from t = 0.0 to t = 0.5
    float factor1 = clamp(t * 2.0, 0.0, 1.0);
    
    // Second half of the gradient: runs from t = 0.5 to t = 1.0
    float factor2 = clamp((t - 0.5) * 2.0, 0.0, 1.0);

    // 3. Chain the two mix() calls
    vec3 firstBlend = mix(color1, color2, factor1);
    vec3 finalColor = mix(firstBlend, color3, factor2);

    FragColor = vec4(finalColor, 1.0);
}