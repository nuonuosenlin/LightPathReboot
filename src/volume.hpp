#pragma once

namespace volume {
// Rasterize only the far faces of a tight enclosure. This also covers the
// near-plane intersection when the camera is inside the scattering medium.
constexpr char vertex[] = R"(#version 330 core
layout(location=0) in vec3 pos;
uniform mat4 vp;
layout(location=1) in vec3 aStart;
layout(location=2) in vec3 aEnd;
layout(location=3) in vec3 aColor;
layout(location=4) in float aSpread;
layout(location=5) in float aBounce;
flat out float bounce;
flat out vec3 start, finish, flux;
flat out float spread;
out vec3 world;
void main(){
    start=aStart;
    finish=aEnd;
    flux=aColor;
    spread=aSpread;
    bounce=aBounce;
    vec3 w=normalize(finish-start);
    vec3 u=normalize(cross(abs(w.y)<.95?vec3(0,1,0):vec3(1,0,0),w));
    vec3 v=cross(w,u);
    float diameter=spread<0.?.14:spread>0.?clamp(.19+spread*length(finish-start),.19,.36):.36;
    // Cover the far side of oblique contact patches. The integral itself
    // remains clipped to the actual segment below.
    world=mix(start,finish+w*(spread>0.?.06:0.),pos.z+.5)+diameter*(pos.x*u+pos.y*v);
    gl_Position=vp*vec4(world,1.);
}
)";

constexpr char fragment[] = R"(#version 330 core
in vec3 world;
out vec4 frag;
uniform sampler2D opaque;
uniform mat4 inverseVP;
uniform vec3 eye;
flat in vec3 start, finish, flux;
flat in float spread, bounce;
uniform vec4 plane;
uniform float time;

// Error function approximation for the integral of the Gaussian density.
vec3 erf3(vec3 x){
    vec3 a=abs(x);
    vec3 t=1.+a*(.278393+a*(.230389+a*(.000972+.078108*a)));
    t*=t;
    return sign(x)*(1.-1./(t*t));
}
void main(){
    vec3 axis=finish-start;
    float len=length(axis);
    axis/=len;
    vec3 ray=normalize(world-eye);
    vec3 rel=eye-start;
    float along=dot(ray,axis), offset=dot(rel,axis);
    // Truncate by the opaque depth of this view, including reflected views.
    float depth=texelFetch(opaque,ivec2(gl_FragCoord.xy),0).r;
    vec2 ndc=2.*gl_FragCoord.xy/vec2(textureSize(opaque,0))-1.;
    vec4 hit=inverseVP*vec4(ndc,depth*2.-1.,1.);
    vec4 nearPoint=inverseVP*vec4(ndc,-1.,1.);
    float lo=length(nearPoint.xyz/nearPoint.w-eye);
    float hi=min(length(world-eye)+.001,length(hit.xyz/hit.w-eye));
    float side=dot(plane,vec4(eye,1.)), turn=dot(plane.xyz,ray);
    if(turn>1e-6) lo=max(lo,-side/turn);
    else if(turn< -1e-6) hi=min(hi,-side/turn);
    else if(side<0.) discard;
    // Deposit each wavelength on the visible opaque surface. An open
    // slit has no depth here, so its transmitted samples leave no stripe.
    vec3 contact=vec3(0.);
    if(spread>0. && depth<1.){
        vec3 p=hit.xyz/hit.w;
        vec3 delta=p-finish;
        float axial=dot(delta,axis);
        if(abs(axial)<.06 && dot(plane,vec4(p,1.))>=0.){
            float pitch=spread*len;
            float radius=clamp(.016+.42*pitch,.016,.075);
            float transverse=length(delta-axis*axial);
            float gain=min(1.,pitch/(1.772454*radius));
            contact=flux*gain*exp(-transverse*transverse/(radius*radius))
                   * (1.-smoothstep(.012,.06,abs(axial)))*2.35;
        }
    }
    frag=vec4(contact,1.);
    if(abs(along)>.00001){
        vec2 caps=vec2(-offset,len-offset)/along;
        lo=max(lo,min(caps.x,caps.y));
        hi=min(hi,max(caps.x,caps.y));
    }else if(offset<0. || offset>len) return;
    if(hi<=lo) return;

    vec3 radial=cross(rel,axis), slope=cross(ray,axis);
    float speed=length(slope);
    float mid=speed<1e-5 ? (lo+hi)*.5 : -dot(radial,slope)/(speed*speed);
    vec3 closest=radial+mid*slope;
    float r2=dot(closest,closest);
    if(r2>=.18*.18) return;
    float halfChord=sqrt(.18*.18-r2)/max(speed,1e-6);
    lo=max(lo,mid-halfChord);
    hi=min(hi,mid+halfChord);
    if(hi<=lo) return;
    float t=clamp(mid,lo,hi);
    // Three radial scales in metres, with a pixel footprint for the fine core.
    float width=max(.0105,t*.61/float(textureSize(opaque,0).y));
    // Reconstruct a continuous fan from the transverse distance
    // between wavelength samples at this point along the beam.
    float s=clamp(offset+along*t,0.,len);
    float pitch=max(0.,spread)*s;
    if(spread>0.) width=clamp(.020+.36*pitch,.020,.096);
    vec3 radii=vec3(width,.036,.093);
    if(spread>0.) radii.yz=vec2(.039,.063);
    if(spread<0.) radii.yz=vec2(.024,.036);
    vec3 density;
    if(speed*(hi-lo)<.0002){
        vec3 d=radial+slope*((lo+hi)*.5);
        density=(hi-lo)*exp(-dot(d,d)/(radii*radii))/(1.772454*radii);
    }else{
        vec3 span=erf3((hi-mid)*speed/radii)-erf3((lo-mid)*speed/radii);
        density=.5*max(span,vec3(0))*exp(-r2/(radii*radii))/speed;
    }
    // Smoothly limit axial glare, without thinning the light at oblique angles.
    density=3.*(1.-exp(-density/3.));

    // Weak forward scattering in air. Use a shared world-space field
    // so the haze stays continuous when a mirror rotates.
    vec3 p=start+s*axis;
    float phase=.77+.32*pow(max(0.,-along),4.)+.14*along*along;
    float drift=phase*(1.+.14*sin(dot(p,vec3(3.2,1.8,2.7))+time*.47)
                            *sin(dot(p,vec3(-1.9,4.1,3.6))-time*.31));
    vec3 core=mix(flux,vec3(max(flux.r,max(flux.g,flux.b))),.23);
    vec3 light=core*density.x*2.23*(.0105/width)+flux*drift*(density.y*.31+density.z*.063);
    if(spread>0.){
        // Compensate the overlap of neighbouring Gaussian profiles; keep
        // the spectral core saturated even where many wavelengths overlap.
        float gain=clamp((.00065+pitch)/(1.772454*width),.011,.94);
        // At grazing views a pixel integrates many neighbouring bands.
        float exposure=.11+.89*smoothstep(.015,.65,abs(ray.y));
        light=flux*gain*exposure*(density.x*.79+drift*(.155*density.y+.031*density.z));
    }else if(spread< -1.5){
        light=flux*(.86*density.x+.30*density.y+.058*density.z);
    }else if(spread<0.){
        light=flux*(.018*density.x+.004*density.y+.001*density.z);
    }
    // Near-eye scattering falls outside the focus range. Fade it smoothly
    // while preserving the on-axis core farther from the camera.
    float inside=1.-smoothstep(.01,.18,length(radial));
    light*=exp(-.017*s-.009*t);
    light*=mix(1.,.07+.93*exp(-speed*speed*44.),inside);
    // Localized surface scatter at a verified internal reflection.
    // Normalize the overlapping rays of the white fan and selected band separately.
    if(bounce>.5){
        float dist=len-s;
        light+=flux*(spread< -1.5?.94:.021)*exp(-dist*dist*740.)
              *(.8*density.x+.52*density.y+.24*density.z);
    }
    frag=vec4(light+contact,1.);
}
)";
}
