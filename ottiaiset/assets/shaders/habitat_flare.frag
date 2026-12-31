#version 450
// A modest, colored anamorphic lens effect for close-range terrarium lamps.
// The shared engine fullscreen triangle provides the 0..1 screen UV.
layout(location=0) in vec2 inUV;
layout(location=0) out vec4 outFragColor;
layout(set=3,binding=1) uniform FlareUBO {
    vec4 screenAspectIntensity;
    vec4 colorPad;
} flare;

float glow(vec2 d, float radius) {
    return exp(-dot(d,d)/(radius*radius));
}

void main() {
    vec2 uv=flare.screenAspectIntensity.xy;
    float aspect=max(flare.screenAspectIntensity.z,0.1);
    float intensity=clamp(flare.screenAspectIntensity.w,0.0,1.0);
    vec3 tint=flare.colorPad.rgb;
    vec2 d=(inUV-uv)*vec2(aspect,1.0);
    float halo=0.24*glow(d,0.034)+0.48*glow(d,0.009);
    float streak=0.42*exp(-abs(d.x)*8.5-abs(d.y)*420.0);
    float streakGlow=0.10*exp(-abs(d.x)*10.0-abs(d.y)*85.0);
    float spike=0.16*exp(-abs(d.y)*55.0-abs(d.x)*380.0);
    vec2 axis=uv-vec2(0.5);
    vec2 g1=(inUV-(vec2(0.5)-axis*0.35))*vec2(aspect,1.0);
    vec2 g2=(inUV-(vec2(0.5)-axis*0.75))*vec2(aspect,1.0);
    float ring=0.08*exp(-pow((length(g1)-0.025)/0.005,2.0));
    float echo=0.08*glow(g2,0.017);
    vec3 col=intensity*(tint*(halo+streak+streakGlow+spike)+mix(tint,vec3(0.28,0.75,1.0),0.45)*(ring+echo));
    col=clamp(col,vec3(0.0),vec3(0.85));
    if(max(col.r,max(col.g,col.b))<0.003) discard;
    outFragColor=vec4(col,max(col.r,max(col.g,col.b)));
}
