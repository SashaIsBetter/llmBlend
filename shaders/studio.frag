#version 450
layout(location=0) in vec3 p;
layout(location=1) in vec3 color;
layout(location=2) in vec4 mat;
layout(location=3) in vec3 edge;
layout(location=0) out vec4 frag;
layout(push_constant) uniform Frame { mat4 matrix; vec4 rows[3]; vec4 sun; } frame;
void main(){
 vec3 n=normalize(cross(dFdy(p),dFdx(p)));
 vec3 eye=inverse(frame.matrix)[3].xyz; // reconstruct view direction via inverse projection
 vec4 q=inverse(frame.matrix)*vec4(0,0,0,1);
 vec3 v=normalize(q.xyz/q.w-p);
 if(dot(n,v)<0)n=-n;
 vec3 l=normalize(frame.sun.xyz),r=reflect(-v,n);
 float m=mat.x, rough=mat.y;
 vec3 c=color*color;
 if(mat.w==1)c*=mix(1.,.2,mod(dot(floor(p*3),vec3(1)),2.));
 if(mat.w==2)c*=.6+.4*cos(80*p.z);
 float spec=pow(max(dot(normalize(l+v),n),0.),mix(150.,4.,rough*rough));
 float sky=.16+.45*(r.z*.5+.5)+1.25*smoothstep(.72,.99,r.z);
 vec3 col=c*(.14+mat.z+max(0.,dot(n,l))*length(frame.sun.xyz)*(1.-.72*m))
 +mix(vec3(.04),c,m)*(sky+spec*2.5);
 col=sqrt(clamp(col*(1.5*col+.22)/(col*(1.46*col+.65)+.17),0.,1.));
 if(mod(frame.sun.w,2.)>.5)col=mix(col,vec3(1.,.52,.16),.32);
 vec3 d=smoothstep(vec3(0),1.15*fwidth(edge),edge);
 if(frame.sun.w>1.5)col=mix(vec3(.42,.91,.89),col*.42,min(d.x,min(d.y,d.z)));
 frag=vec4(col,1);
}
