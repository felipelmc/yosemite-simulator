uniform sampler2D photo;
uniform vec4 rect;
uniform vec4 fall;
uniform float timer, water, sky, dusk, winter;
uniform bool bigFall;
varying vec2 coord;

float hash(vec2 p){
  vec3 p3=fract(vec3(p.xyx)*.1031);
  p3+=dot(p3,p3.yzx+33.33);
  return fract((p3.x+p3.y)*p3.z);
}
float noise(vec2 p){
  vec2 i=floor(p), f=fract(p);
  f=f*f*(3.-2.*f);
  return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
vec3 samplePhoto(vec2 p){
  return texture2D(photo,vec2(p.x,1.-p.y)).rgb;
}
void main(){
  vec2 p=rect.xy+coord*rect.zw;
  float t=timer;
  vec3 c=samplePhoto(p);
  // Lighting and motion are confined to the corresponding details of each view.
  if(p.y<sky) {
    float high=smoothstep(.61,.9,c.b)*smoothstep(.02,.16,c.b-c.r);
    float a=sin(t*.049)*.026;
    vec2 cloud=p+vec2(a,.002*sin(.16*t))*high*(1.-smoothstep(sky*.55,sky,p.y))*smoothstep(.03,.14,p.x)*(1.-smoothstep(.86,.97,p.x));
    vec3 moved=samplePhoto(cloud);
    c=mix(c,moved,smoothstep(.62,.85,moved.b));
  }
  if(p.y>water) {
    float deep=smoothstep(water,water+.16,p.y);
    float ripple=noise(vec2(p.x*140.+t*.4,p.y*390.+t*1.65));
    float swell=noise(vec2(p.x*22.,p.y*109.-t*.85));
    float m=smoothstep(water,water+.03,p.y)*(.35+.65*deep);
    m*=smoothstep(-.04,.06,c.b-c.g*.7);
    vec2 wave=vec2((ripple-.5)*.0014,(swell-.5)*.0038+(ripple-.5)*.0024);
    c=samplePhoto(p+m*wave);
    c+=m*(.037*(swell-.5)+.05*smoothstep(.79,1.,ripple));
  }
  if(fall.w>.0 && p.y>fall.y && p.y<fall.y+fall.w){
    float h=(p.y-fall.y)/fall.w;
    float center=fall.x-fall.z*h*(bigFall?.98:.6);
    float x=(p.x-center)/fall.z;
    if(abs(x)<1.7){
      float amount=(1.-smoothstep(.61,1.45,abs(x)))*smoothstep(0.,.15,h)*(1.-smoothstep(.8,1.,h));
      amount*=smoothstep(.25,.77,c.b);
      float streak=noise(vec2(x*12.,sqrt(h)*27.-t*9.));
      float drop=noise(vec2(x*4.2,sqrt(h)*13.-t*4.));
      vec3 spray=samplePhoto(p+vec2((streak-.5)*fall.z*.12,(drop-.5)*fall.w*.068));
      c=mix(c,spray,.52*amount)+amount*((streak-.5)*.16+(drop-.5)*.23);
    }
  }
  if(bigFall){
    float cloud=noise(p*vec2(8.,13.)+vec2(t*.16,t*.11));
    c+=vec3(1.,.96,.91)*.14*cloud*exp(-pow(abs(p.y-.704+sin(p.x*9.+t*.65)*.032),2.)*39.);
  }
  float light=dot(c,vec3(.24,.65,.11));
  // Cool shadow tones give way to warm afternoon light on sunlit granite.
  vec3 graded=mix(vec3(light),c,.92);
  graded*=vec3(1.06,1.02,.94);
  graded+=vec3(.002,.02,.03)*(1.-light);
  graded+=vec3(.028,.011,-.008)*smoothstep(.39,.79,light);
  graded-=vec3(.01,.004,.0)*(1.-smoothstep(.0,.1,light));
  c=mix(graded,c,.78*winter);
  if(dusk>0.){
    float side=pow(1.-p.x,3.);
    c=mix(c,c*vec3(1.05,.77,.63)+vec3(.055,.004,.041)+vec3(.43,.19,.05)*side,dusk);
  }
  if(winter>0.){
    vec3 cool=mix(vec3(light),c,.44)*vec3(.83,.931,1.04);
    c=mix(c,cool+vec3(.105,.126,.14)*(1.-light),winter);
    c+=.032*winter*noise(p*vec2(4.,11.)+vec2(.054*t,0));
  }
  c*=1.-.25*dot(coord-.5,coord-.5);
  gl_FragColor=vec4(c,1.);
}
