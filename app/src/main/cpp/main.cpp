#include <android_native_app_glue.h>
#include <android/log.h>
#include <android/input.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <cmath>
#include <algorithm>
#include <vector>
#include <string>
#include <cstdio>
#include <time.h>
#include <cstdint>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"KIXJetCombat2D",__VA_ARGS__)
static constexpr float PI=3.14159265358979323846f;
static float clampf(float v,float a,float b){return std::max(a,std::min(b,v));}
static float smooth(float a,float b,float k,float dt){return a+(b-a)*(1.0f-expf(-k*dt));}
struct V2{float x=0,y=0;};
struct Engine{
 android_app* app=nullptr; EGLDisplay display=EGL_NO_DISPLAY; EGLSurface surface=EGL_NO_SURFACE; EGLContext context=EGL_NO_CONTEXT;
 GLuint program=0; GLint colorLoc=-1; int w=1,h=1; bool ready=false;
 float x=0,y=0,heading=0,speed=95,maxSpeed=330,throttle=.34f,turn=0,camX=0,camY=0,zoom=1;
 float camDragX=0,camDragY=0,joyX=0,joyY=0; int joyId=-1,camId=-1,boostId=-1;
 bool boost=false,airbrake=false,flaps=false,fire=false,flare=false;
 float firePulse=0,flarePulse=0,flapPulse=0,airPulse=0,camSmoothX=0,camSmoothY=0;
 float lastTime=0; int missiles=6,flares=8; std::vector<float> verts;
};
static const char* VS="attribute vec2 aPos; void main(){gl_Position=vec4(aPos,0.0,1.0);}";
static const char* FS="precision mediump float; uniform vec4 uColor; void main(){gl_FragColor=uColor;}";
static GLuint shader(GLenum t,const char*s){GLuint q=glCreateShader(t);glShaderSource(q,1,&s,nullptr);glCompileShader(q);GLint ok=0;glGetShaderiv(q,GL_COMPILE_STATUS,&ok);if(!ok){char b[512];glGetShaderInfoLog(q,512,nullptr,b);LOGE("shader %s",b);glDeleteShader(q);return 0;}return q;}
static bool init(Engine&e){
 e.display=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(e.display==EGL_NO_DISPLAY||!eglInitialize(e.display,nullptr,nullptr))return false;
 const EGLint cfg[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
 EGLConfig c;EGLint n=0;if(!eglChooseConfig(e.display,cfg,&c,1,&n)||!n)return false;
 EGLint fmt=0;eglGetConfigAttrib(e.display,c,EGL_NATIVE_VISUAL_ID,&fmt);ANativeWindow_setBuffersGeometry(e.app->window,0,0,fmt);
 const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};e.context=eglCreateContext(e.display,c,EGL_NO_CONTEXT,ca);
 e.surface=eglCreateWindowSurface(e.display,c,e.app->window,nullptr);
 if(e.context==EGL_NO_CONTEXT||e.surface==EGL_NO_SURFACE||!eglMakeCurrent(e.display,e.surface,e.surface,e.context))return false;
 eglQuerySurface(e.display,e.surface,EGL_WIDTH,&e.w);eglQuerySurface(e.display,e.surface,EGL_HEIGHT,&e.h);
 GLuint a=shader(GL_VERTEX_SHADER,VS),b=shader(GL_FRAGMENT_SHADER,FS);if(!a||!b)return false;
 e.program=glCreateProgram();glAttachShader(e.program,a);glAttachShader(e.program,b);glBindAttribLocation(e.program,0,"aPos");glLinkProgram(e.program);glDeleteShader(a);glDeleteShader(b);
 GLint ok=0;glGetProgramiv(e.program,GL_LINK_STATUS,&ok);if(!ok)return false;e.colorLoc=glGetUniformLocation(e.program,"uColor");
 glViewport(0,0,e.w,e.h);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);eglSwapInterval(e.display,1);e.ready=true;LOGE("2D GLES ready %dx%d",e.w,e.h);return true;
}
static void shutdown(Engine&e){e.ready=false;if(e.display!=EGL_NO_DISPLAY){eglMakeCurrent(e.display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(e.program)glDeleteProgram(e.program);if(e.surface!=EGL_NO_SURFACE)eglDestroySurface(e.display,e.surface);if(e.context!=EGL_NO_CONTEXT)eglDestroyContext(e.display,e.context);eglTerminate(e.display);}e.display=EGL_NO_DISPLAY;e.surface=EGL_NO_SURFACE;e.context=EGL_NO_CONTEXT;}
static void push(std::vector<float>&v,float x,float y){v.push_back(x);v.push_back(y);}
static void line(std::vector<float>&v,float x,float y,float X,float Y){push(v,x,y);push(v,X,Y);}
static void rect(std::vector<float>&v,float x,float y,float w,float h){line(v,x,y,x+w,y);line(v,x+w,y,x+w,y+h);line(v,x+w,y+h,x,y+h);line(v,x,y+h,x,y);}
static void tri(std::vector<float>&v,V2 a,V2 b,V2 c){push(v,a.x,a.y);push(v,b.x,b.y);push(v,c.x,c.y);}
static void batch(Engine&e,const std::vector<float>&v,float r,float g,float b,GLenum mode=GL_LINES,float alpha=1){
 if(v.empty())return;glUseProgram(e.program);glUniform4f(e.colorLoc,r,g,b,alpha);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,v.data());glDrawArrays(mode,0,(GLsizei)(v.size()/2));glDisableVertexAttribArray(0);
}
static void text(std::vector<float>&v,const char*s,float x,float y,float scale){
 static const unsigned char font[42][5]={
 {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
 {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},
 {0,0,0,0,0},{8,8,8,8,8},{0,96,96,0,0},{8,20,34,65,0},{62,65,65,65,62},{127,127,127,127,127}};
 for(const char*p=s;*p;++p){char c=*p;if(c==' '){x+=scale*4;continue;}int idx=c>='0'&&c<='9'?c-'0':(c>='A'&&c<='Z'?10+c-'A':36);for(int col=0;col<5;col++)for(int row=0;row<7;row++)if(font[idx][col]&(1<<row)){float xx=x+col*scale,yy=y+(6-row)*scale;line(v,xx,yy,xx+scale*.72f,yy);}x+=scale*7;}
}
static V2 worldToScreen(const Engine&e,float wx,float wy){float aspect=(float)e.w/(float)e.h;float s=0.82f*e.zoom;return {(wx-e.camX)*s/(aspect*190.0f),(wy-e.camY)*s/190.0f};}
static void drawWorld(Engine&e){
 std::vector<float> grid,features;float spanX=220.0f/e.zoom,spanY=240.0f/e.zoom;
 int ix=(int)floorf((e.camX-spanX)/35),iy=(int)floorf((e.camY-spanY)/35);
 for(int x=ix;x<ix+16;x++)for(int y=iy;y<iy+18;y++){
  V2 a=worldToScreen(e,x*35,y*35),b=worldToScreen(e,(x+1)*35,y*35),c=worldToScreen(e,x*35,(y+1)*35);
  line(grid,a.x,a.y,b.x,b.y);line(grid,a.x,a.y,c.x,c.y);
 }
 batch(e,grid,.18f,.39f,.15f);
 // Runway fixed in world; camera can pan to inspect it.
 V2 r1=worldToScreen(e,-23,-180),r2=worldToScreen(e,23,-180),r3=worldToScreen(e,23,90),r4=worldToScreen(e,-23,90);
 line(features,r1.x,r1.y,r2.x,r2.y);line(features,r2.x,r2.y,r3.x,r3.y);line(features,r3.x,r3.y,r4.x,r4.y);line(features,r4.x,r4.y,r1.x,r1.y);
 for(int k=0;k<7;k++){float yy=-160+k*38;V2 a=worldToScreen(e,-2,yy),b=worldToScreen(e,2,yy+16);line(features,a.x,a.y,b.x,b.y);}
 // Stylised fields and small water/rock patches.
 for(int k=-5;k<=5;k++){V2 p=worldToScreen(e,k*68+22,160+((k*37)%95));rect(features,p.x,p.y,.012f,.008f);}
 batch(e,features,.75f,.78f,.61f);
}
static void drawJet(Engine&e){
 std::vector<float> v;float a=e.heading,cs=cosf(a),sn=sinf(a);
 auto rot=[&](float x,float y){return V2{x*cs-y*sn,x*sn+y*cs};};
 auto point=[&](float x,float y){V2 p=rot(x,y);return V2{p.x,p.y};};
 tri(v,point(0,.12f),point(-.045f,-.045f),point(.045f,-.045f));
 tri(v,point(-.018f,-.005f),point(-.15f,-.065f),point(-.105f,-.105f));
 tri(v,point(.018f,-.005f),point(.15f,-.065f),point(.105f,-.105f));
 tri(v,point(0,-.075f),point(-.065f,-.14f),point(.065f,-.14f));
 batch(e,v,.62f,.68f,.72f,GL_TRIANGLES);
 std::vector<float> details;line(details,point(0,.09f).x,point(0,.09f).y,point(0,-.10f).x,point(0,-.10f).y);
 line(details,point(-.01f,.02f).x,point(-.01f,.02f).y,point(.01f,.02f).x,point(.01f,.02f).y);
 batch(e,details,.08f,.18f,.23f);
 if(e.boost){std::vector<float> flame;tri(flame,point(-.018f,-.12f),point(.018f,-.12f),point(0,-.23f-(e.speed/e.maxSpeed)*.06f));batch(e,flame,1,.48f,.08f,GL_TRIANGLES);}
}
static void button(std::vector<float>&v,float x,float y,float w,float h){rect(v,x,y,w,h);}
static void drawHUD(Engine&e){
 std::vector<float> ui,labels,digits;
 // Top information strip and speed progress.
 rect(ui,-.94f,.82f,1.88f,.12f);rect(ui,-.88f,.68f,1.76f,.035f);
 line(ui,-.86f,.697f,-.86f+1.72f*clampf(e.speed/e.maxSpeed,0,1),.697f);
 text(labels,"KIX JET COMBAT",-.88f,.865f,.014f);
 text(labels,"SPD",-.86f,.735f,.013f);text(labels,"KMH",.60f,.735f,.012f);
 text(labels,"CAM DRAG TO LOOK",-.45f,.62f,.011f);
 // Left virtual joystick.
 rect(ui,-.91f,-.89f,.48f,.48f);std::vector<float> joy;float jx=-.67f+e.joyX*.12f,jy=-.65f-e.joyY*.12f;
 for(int i=0;i<32;i++){float a=i*2*PI/32,b=(i+1)*2*PI/32;line(joy,-.67f+cosf(a)*.18f,-.65f+sinf(a)*.18f,-.67f+cosf(b)*.18f,-.65f+sinf(b)*.18f);}
 rect(joy,jx-.055f,jy-.055f,.11f,.11f);
 // Right-side touch buttons in a vertical column.
 button(ui,.57f,.35f,.34f,.14f);button(ui,.57f,.16f,.34f,.14f);button(ui,.57f,-.03f,.34f,.14f);button(ui,.57f,-.22f,.34f,.14f);button(ui,.57f,-.41f,.34f,.14f);
 text(labels,"BOOST",.65f,.405f,.014f);text(labels,"AIRBRAKE",.61f,.215f,.012f);text(labels,"FLAPS",.66f,.025f,.014f);text(labels,"FIRE",.68f,-.165f,.014f);text(labels,"FLARE",.65f,-.355f,.014f);
 // speed and state readout
 char buf[32];int kmh=(int)(e.speed*3.6f);snprintf(buf,sizeof(buf),"%03d",kmh);text(digits,buf,-.55f,.735f,.018f);
 int pct=(int)(e.speed/e.maxSpeed*100);snprintf(buf,sizeof(buf),"%02d%%",pct);text(labels,"SPD PROGRESS",-.86f,.625f,.010f);text(labels,buf,.66f,.625f,.012f);
 text(labels,e.boost?"AB ON":"AB OFF",-.86f,.53f,.012f);text(labels,e.airbrake?"BRAKE ON":"BRAKE OFF",-.86f,.48f,.012f);text(labels,e.flaps?"FLAPS ON":"FLAPS OFF",-.86f,.43f,.012f);
 text(labels,"CAM +/-",-.86f,.36f,.011f);
 batch(e,ui,.18f,.27f,.30f);batch(e,joy,.35f,.88f,.78f);batch(e,labels,.76f,.94f,.82f);batch(e,digits,1,.82f,.32f);
}
static void update(Engine&e,float dt){
 dt=clampf(dt,.001f,.04f);float turnInput=e.joyX;
 e.throttle=clampf(0.42f+e.joyY*0.48f,0.0f,1.0f);
 float turnRate=(e.flaps?1.65f:1.18f)*(e.speed/180.0f)*(e.airbrake?.72f:1.0f);
 e.heading+=turnInput*turnRate*dt;
 float target=e.boost?e.maxSpeed:(70.0f+e.throttle*190.0f);
 if(e.airbrake)target*=.48f;
 if(e.flaps)target*=.82f;
 e.speed=smooth(e.speed,target,e.boost?1.1f:(e.airbrake?3.5f:1.5f),dt);
 float dx=sinf(e.heading)*e.speed*dt,dy=cosf(e.heading)*e.speed*dt;
 e.x+=dx;e.y+=dy;
 // Camera follows by default; finger drag adds a free-look offset.
 e.camX=smooth(e.camX,e.x+e.camDragX,3.0f,dt);e.camY=smooth(e.camY,e.y+e.camDragY,3.0f,dt);
 e.firePulse=std::max(0.0f,e.firePulse-dt);e.flarePulse=std::max(0.0f,e.flarePulse-dt);
}
static void render(Engine&e,float dt){if(!e.ready)return;update(e,dt);glViewport(0,0,e.w,e.h);glClearColor(.075f,.13f,.10f,1);glClear(GL_COLOR_BUFFER_BIT);drawWorld(e);drawJet(e);drawHUD(e);if(!eglSwapBuffers(e.display,e.surface))LOGE("swap failed");}
static bool inside(float x,float y,float l,float b,float r,float t){return x>=l&&x<=r&&y>=b&&y<=t;}
static int32_t input(android_app*app,AInputEvent*ev){
 Engine*e=(Engine*)app->userData;if(!e||AInputEvent_getType(ev)!=AINPUT_EVENT_TYPE_MOTION)return 0;
 int action=AMotionEvent_getAction(ev),mask=action&AMOTION_EVENT_ACTION_MASK,index=(action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
 if(mask==AMOTION_EVENT_ACTION_DOWN||mask==AMOTION_EVENT_ACTION_POINTER_DOWN){
  int id=AMotionEvent_getPointerId(ev,index);float x=AMotionEvent_getX(ev,index)/e->w*2-1;float y=1-AMotionEvent_getY(ev,index)/e->h*2;
  if(inside(x,y,-.92f,-.91f,-.42f,-.40f)&&e->joyId<0){e->joyId=id;e->joyX=e->joyY=0;return 1;}
  if(inside(x,y,.55f,.34f,.94f,.51f)){e->boost=true;e->boostId=id;return 1;}
  if(inside(x,y,.55f,.15f,.94f,.32f)){e->airbrake=true;return 1;}
  if(inside(x,y,.55f,-.04f,.94f,.13f)){e->flaps=true;return 1;}
  if(inside(x,y,.55f,-.23f,.94f,-.06f)){e->firePulse=.25f;if(e->missiles>0)--e->missiles;return 1;}
  if(inside(x,y,.55f,-.42f,.94f,-.25f)){e->flarePulse=.5f;if(e->flares>0)--e->flares;return 1;}
  if(e->camId<0&&y>-.30f&&x>-.35f){e->camId=id;e->camDragX=0;e->camDragY=0;e->camSmoothX=x;e->camSmoothY=y;return 1;}
  return 1;
 }
 if(mask==AMOTION_EVENT_ACTION_MOVE){
  for(size_t i=0;i<AMotionEvent_getPointerCount(ev);++i){int id=AMotionEvent_getPointerId(ev,i);float x=AMotionEvent_getX(ev,i)/e->w*2-1;float y=1-AMotionEvent_getY(ev,i)/e->h*2;
   if(id==e->joyId){e->joyX=clampf((x+.67f)/.18f,-1,1);e->joyY=clampf((y+.65f)/.18f,-1,1);}
   if(id==e->camId){float dx=x-e->camSmoothX,dy=y-e->camSmoothY;e->camDragX=clampf(e->camDragX-dx*130.0f,-280,280);e->camDragY=clampf(e->camDragY-dy*130.0f,-320,320);e->camSmoothX=x;e->camSmoothY=y;}
  }return 1;
 }
 if(mask==AMOTION_EVENT_ACTION_UP||mask==AMOTION_EVENT_ACTION_POINTER_UP||mask==AMOTION_EVENT_ACTION_CANCEL){
  int id=mask==AMOTION_EVENT_ACTION_CANCEL?-1:AMotionEvent_getPointerId(ev,index);
  if(id==-1||id==e->joyId){e->joyId=-1;e->joyX=e->joyY=0;}
  if(id==-1||id==e->camId){e->camId=-1;}
  if(id==-1||id==e->boostId){e->boostId=-1;e->boost=false;}
  if(id==-1)e->airbrake=e->flaps=false;
  else if(mask==AMOTION_EVENT_ACTION_UP){e->airbrake=false;e->flaps=false;}
  return 1;
 }return 1;
}
static void command(android_app*app,int32_t cmd){Engine*e=(Engine*)app->userData;if(!e)return;if(cmd==APP_CMD_INIT_WINDOW&&app->window&&!e->ready)init(*e);if(cmd==APP_CMD_TERM_WINDOW)shutdown(*e);}
void android_main(android_app*app){Engine e{};e.app=app;app->userData=&e;app->onAppCmd=command;app->onInputEvent=input;int64_t prev=0;while(true){int events;android_poll_source*src=nullptr;int id;do{id=ALooper_pollOnce(e.ready?0:-1,nullptr,&events,(void**)&src);if(id>=0&&src)src->process(app,src);if(app->destroyRequested){shutdown(e);return;}}while(id>=0);if(e.ready){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);int64_t now=(int64_t)t.tv_sec*1000000000LL+t.tv_nsec;float dt=prev?(now-prev)/1e9f:1.0f/60.0f;prev=now;render(e,dt);}}}
