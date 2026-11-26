#ifndef QLCG_FIRE_SHADERS_H
#define QLCG_FIRE_SHADERS_H

#define FIRE_VERTEX_INPUTS \
    "layout(location=0) in vec2 aCorner;\n" \
    "uniform mat4 uVP;\n" \
    "uniform vec4 uFire;uniform bool uForeground;\n"

#define FIRE_FOREGROUND \
    "  if(uForeground)gl_Position.z=(gl_Position.z+gl_Position.w)*0.025-gl_Position.w;\n"

#define FIRE_OUTPUTS \
    "layout(location=0) out vec4 color;\n" \
    "layout(location=1) out vec4 material;\n" \
    "vec3 fireColor(float heat){\n" \
    "  vec3 amber=mix(vec3(0.98,0.12,0.012),vec3(1.0,0.61,0.055),smoothstep(0.04,0.63,heat));\n" \
    "  return mix(amber,vec3(1.0,0.98,0.69),smoothstep(0.52,1.0,heat));\n" \
    "}\n"

static const char FIRE_SIMPLE_VS[] =
    FIRE_VERTEX_INPUTS
    "uniform vec3 uAnim;\n"
    "out float vHeat;\n"
    "void main(){\n"
    "  int tongue=gl_InstanceID/20;\n"
    "  int side=gl_InstanceID%5;\n"
    "  int ring=(gl_InstanceID/5)%4+int(aCorner.y>0.0);\n"
    "  float angle=1.2566371*float(side+int(aCorner.x>0.0))+uAnim.y;\n"
    "  const float levels[5]=float[5](0.0,0.18,0.44,0.72,1.0);\n"
    "  const float widths[5]=float[5](0.76,1.0,0.77,0.36,0.0);\n"
    "  float h=levels[ring],width=widths[ring];\n"
    "  float a=float(tongue)*2.0944+uAnim.y;\n"
    "  vec2 dir=vec2(cos(a),sin(a));\n"
    "  float t=uAnim.x+float(tongue)*1.71;\n"
    "  float height=(tongue==0?0.86:0.58)+0.095*sin(t*4.0)+0.035*sin(t*7.0);\n"
    "  vec2 root=tongue==0?vec2(0.0):dir*0.22;\n"
    "  vec2 bend=vec2(sin(t*2.6-h*4.2),cos(t*2.1-h*3.7));\n"
    "  vec2 xz=root*(1.0-0.39*h)+bend*(0.04+0.18*h)*h;\n"
    "  xz+=vec2(cos(angle+0.32*h),sin(angle+0.32*h))*width*(tongue==0?0.25:0.15);\n"
    "  vHeat=clamp(1.02-0.93*h-0.13*float(tongue!=0)+0.055*cos(angle),0.0,1.0);\n"
    "  vec3 p=vec3(xz.x,height*h-0.025,xz.y);\n"
    "  gl_Position=uVP*vec4(uFire.xyz+uFire.w*p,1.0);\n"
    FIRE_FOREGROUND
    "}\n";

static const char FIRE_SIMPLE_FS[] =
    FIRE_OUTPUTS
    "uniform vec3 uAnim;\n"
    "in float vHeat;\n"
    "void main(){color=vec4(fireColor(vHeat),uAnim.z);material=vec4(0.0,0.0,0.0,uAnim.z);}\n";

static const char FIRE_VOLUME_VS[] =
    FIRE_VERTEX_INPUTS
    "uniform vec3 uRight,uUp;\n"
    "uniform float uStep;\n"
    "out vec3 vLocal;\n"
    "void main(){\n"
    "  float z=0.64-(float(gl_InstanceID)+0.5)*uStep;\n"
    "  float halfWidth=sqrt(max(0.0,0.64*0.64-z*z));\n"
    "  vLocal=vec3(0.0,0.48,0.0)+cross(uUp,uRight)*z+(uRight*aCorner.x+uUp*aCorner.y)*halfWidth;\n"
    "  gl_Position=uVP*vec4(uFire.xyz+vLocal*uFire.w,1.0);\n"
    FIRE_FOREGROUND
    "}\n";

static const char FIRE_VOLUME_FS[] =
    FIRE_OUTPUTS
    "uniform vec3 uAnim;\n"
    "uniform float uStep;\n"
    "in vec3 vLocal;\n"
    "float plume(vec3 p,vec2 base,vec2 lean,float height,float width){\n"
    "  float h=clamp((p.y+0.04)/height,0.0,1.0);\n"
    "  vec2 axis=base*(1.0-0.34*h)+lean*h*h;\n"
    "  float radius=width*(1.0-h)*(0.82+0.38*smoothstep(0.0,0.20,h));\n"
    "  return (radius-length(p.xz-axis)-max(0.0,p.y-height))/width;\n"
    "}\n"
    "void main(){\n"
    "  vec3 p=vLocal;float y=p.y;\n"
    "  if(y < -0.05 || y>1.08 || dot(p.xz,p.xz)>0.22) discard;\n"
    "  float t=uAnim.x;\n"
    "  vec3 flow=vec3(p.x*12.0,y*9.5-t*3.5,p.z*12.0);\n"
    "  vec2 curl=sin(flow.y+vec2(1.3,-0.8)+1.7*sin(flow.zx+flow.y*0.43));\n"
    "  p.xz-=(0.023+0.076*max(y,0.0))*curl;\n"
    "  float field=plume(p,vec2(0.0),vec2(0.065,-0.055),0.96+0.085*sin(t*3.2),0.245);\n"
    "  for(int i=0;i<3;i++){\n"
    "    float a=uAnim.y+float(i)*2.0944;vec2 dir=vec2(cos(a),sin(a));\n"
    "    float height=0.63+0.14*sin(t*2.8+a);\n"
    "    field=max(field,plume(p,0.22*dir,0.08*dir.yx,height,0.158));\n"
    "  }\n"
    "  float ripple=sin(1.8*flow.y+flow.x+1.6*sin(flow.z-flow.y))*0.13;\n"
    "  field+=ripple+0.06*sin(2.4*flow.z+flow.y*2.9+1.3*curl.x);\n"
    "  float envelope=smoothstep(-0.05,0.055,y)*(1.0-smoothstep(0.91,1.08,y));\n"
    "  float sheet=1.0-smoothstep(0.05,0.34,abs(field-0.43-0.16*sin(flow.y+1.8*curl.y)));\n"
    "  float density=smoothstep(0.01,0.36,field)*envelope*(0.75+0.45*sheet);\n"
    "  if(density<0.002) discard;\n"
    "  float heat=0.10+0.87*field+0.34*(1.0-y)-0.19*y+0.25*sheet;\n"
    "  float alpha=1.0-exp(-19.0*uStep*density*uAnim.z);\n"
    "  color=vec4(fireColor(heat),alpha);material=vec4(0.0,0.0,0.0,alpha);\n"
    "}\n";

#undef FIRE_VERTEX_INPUTS
#undef FIRE_OUTPUTS
#undef FIRE_FOREGROUND
#endif
