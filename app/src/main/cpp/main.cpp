#include <android_native_app_glue.h>
#include <android/log.h>
#include <android/input.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdio>
#include <time.h>

#define LOG_TAG "KIXJetCombat"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static constexpr float PI = 3.1415926535f;
static constexpr float DEG = PI / 180.0f;

struct Vec3 {
    float x=0, y=0, z=0;
    Vec3 operator+(const Vec3& b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(const Vec3& b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
};
static float dot(const Vec3& a,const Vec3& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static Vec3 cross(const Vec3& a,const Vec3& b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static Vec3 normalized(const Vec3& v){float n=sqrtf(dot(v,v));return n>0.0001f?v*(1.0f/n):Vec3{0,0,0};}
static float clampf(float v,float lo,float hi){return std::max(lo,std::min(hi,v));}
static float smooth(float current,float target,float rate,float dt){return current+(target-current)*(1.0f-expf(-rate*dt));}

struct Mat4 { float v[16]{}; };
static Mat4 identity(){Mat4 m{};m.v[0]=m.v[5]=m.v[10]=m.v[15]=1;return m;}
static Mat4 multiply(const Mat4&a,const Mat4&b){
    Mat4 r{};
    for(int c=0;c<4;c++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)
        r.v[c*4+row]+=a.v[k*4+row]*b.v[c*4+k];
    return r;
}
static Mat4 translation(float x,float y,float z){Mat4 m=identity();m.v[12]=x;m.v[13]=y;m.v[14]=z;return m;}
static Mat4 rotationX(float a){Mat4 m=identity();float c=cosf(a),s=sinf(a);m.v[5]=c;m.v[6]=s;m.v[9]=-s;m.v[10]=c;return m;}
static Mat4 rotationY(float a){Mat4 m=identity();float c=cosf(a),s=sinf(a);m.v[0]=c;m.v[2]=-s;m.v[8]=s;m.v[10]=c;return m;}
static Mat4 rotationZ(float a){Mat4 m=identity();float c=cosf(a),s=sinf(a);m.v[0]=c;m.v[1]=s;m.v[4]=-s;m.v[5]=c;return m;}
static Mat4 perspective(float fovy,float aspect,float nearZ,float farZ){
    Mat4 m{};float f=1.0f/tanf(fovy*0.5f);m.v[0]=f/aspect;m.v[5]=f;
    m.v[10]=(farZ+nearZ)/(nearZ-farZ);m.v[11]=-1;m.v[14]=(2*farZ*nearZ)/(nearZ-farZ);return m;
}
static Mat4 lookAt(const Vec3& eye,const Vec3& target,const Vec3& up){
    Vec3 f=normalized(target-eye),s=normalized(cross(f,up)),u=cross(s,f);
    Mat4 m=identity();
    m.v[0]=s.x;m.v[4]=s.y;m.v[8]=s.z;
    m.v[1]=u.x;m.v[5]=u.y;m.v[9]=u.z;
    m.v[2]=-f.x;m.v[6]=-f.y;m.v[10]=-f.z;
    m.v[12]=-dot(s,eye);m.v[13]=-dot(u,eye);m.v[14]=dot(f,eye);
    return m;
}

static const char* VS =
    "attribute vec3 aPosition; uniform mat4 uMVP; "
    "void main(){ gl_Position=uMVP*vec4(aPosition,1.0); }";
static const char* FS =
    "precision mediump float; uniform vec4 uColor; "
    "void main(){ gl_FragColor=uColor; }";

static GLuint compileShader(GLenum type,const char* src){
    GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[512]{};glGetShaderInfoLog(s,sizeof(log),nullptr,log);LOGE("Shader: %s",log);glDeleteShader(s);return 0;}
    return s;
}
static GLuint makeProgram(){
    GLuint vs=compileShader(GL_VERTEX_SHADER,VS),fs=compileShader(GL_FRAGMENT_SHADER,FS);
    if(!vs||!fs)return 0;GLuint p=glCreateProgram();glAttachShader(p,vs);glAttachShader(p,fs);
    glBindAttribLocation(p,0,"aPosition");glLinkProgram(p);glDeleteShader(vs);glDeleteShader(fs);
    GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){glDeleteProgram(p);return 0;}return p;
}

static const GLfloat FUSELAGE[] = {
  0,0,-3.0f, -0.28f,-0.12f,1.5f, 0.28f,-0.12f,1.5f,
  0,0.22f,-2.0f, 0,0,-3.0f, 0.28f,-0.12f,1.5f,
  0,0.22f,-2.0f, -0.28f,-0.12f,1.5f, 0,0,-3.0f,
  0,0.22f,-2.0f, 0.28f,-0.12f,1.5f, 0,0.35f,0.8f,
  0,0.22f,-2.0f, 0,0.35f,0.8f, -0.28f,-0.12f,1.5f,
  -0.28f,-0.12f,1.5f, 0,0.35f,0.8f, 0.28f,-0.12f,1.5f
};
static const GLfloat WINGS[] = {
  -0.18f,0,0.1f, -2.45f,-0.05f,1.05f, -0.25f,-0.08f,1.0f,
  0.18f,0,0.1f, 0.25f,-0.08f,1.0f, 2.45f,-0.05f,1.05f,
  -0.18f,0,0.1f, -0.25f,-0.08f,1.0f, -1.35f,-0.04f,0.35f,
  0.18f,0,0.1f, 1.35f,-0.04f,0.35f, 0.25f,-0.08f,1.0f
};
static const GLfloat TAIL[] = {
  -0.12f,0.04f,1.0f, -1.0f,0.02f,1.8f, -0.18f,-0.04f,1.75f,
  0.12f,0.04f,1.0f, 0.18f,-0.04f,1.75f, 1.0f,0.02f,1.8f,
  0,0.10f,0.75f, 0,1.05f,1.85f, 0,0.04f,2.0f,
  0,0.10f,0.75f, -0.12f,0.04f,1.0f, 0,1.05f,1.85f,
  0,0.10f,0.75f, 0,1.05f,1.85f, 0.12f,0.04f,1.0f
};
static const GLfloat CANOPY[] = {
  -0.19f,0.19f,-1.8f, 0.19f,0.19f,-1.8f, 0,0.48f,-0.75f,
  -0.19f,0.19f,-1.8f, 0,0.48f,-0.75f, -0.05f,0.25f,-0.55f,
  0.19f,0.19f,-1.8f, 0.05f,0.25f,-0.55f, 0,0.48f,-0.75f
};
static const GLfloat ENGINE_NOZZLE[] = {
  -0.22f,-0.10f,1.35f, 0.22f,-0.10f,1.35f, 0.18f,-0.20f,1.75f,
  -0.22f,-0.10f,1.35f, 0.18f,-0.20f,1.75f, -0.18f,-0.20f,1.75f
};

struct Engine {
    android_app* app=nullptr;
    EGLDisplay display=EGL_NO_DISPLAY; EGLSurface surface=EGL_NO_SURFACE; EGLContext context=EGL_NO_CONTEXT;
    GLuint program=0; GLint mvpLoc=-1,colorLoc=-1; int width=1,height=1; bool initialized=false;
    bool touching=false,afterburner=false; float anchorX=0,anchorY=0,stickX=0,stickY=0;
    Vec3 position{0,18,0}, velocity{0,0,-70};
    float pitch=0,roll=0,yaw=0,speed=70,throttle=0.58f,gForce=1,flightTime=0;
    Vec3 cameraPosition{0,21,12};
    std::vector<GLfloat> terrain;
};

static void buildTerrain(Engine& e){
    const int cells=72;const float step=5.0f;const float start=-cells*step*0.5f;
    auto heightAt=[](float x,float z){
        float r1=sqrtf((x+55)*(x+55)+(z+45)*(z+45));
        float r2=sqrtf((x-65)*(x-65)+(z-35)*(z-35));
        float h1=std::max(0.0f,1.0f-r1/65.0f);
        float h2=std::max(0.0f,1.0f-r2/48.0f);
        return -5.0f + h1*h1*30.0f + h2*h2*22.0f + 1.2f*sinf(x*0.055f)*cosf(z*0.05f);
    };
    e.terrain.reserve(cells*cells*6*3);
    for(int z=0;z<cells;z++)for(int x=0;x<cells;x++){
        float x0=start+x*step,z0=start+z*step,x1=x0+step,z1=z0+step;
        float h00=heightAt(x0,z0),h10=heightAt(x1,z0),h01=heightAt(x0,z1),h11=heightAt(x1,z1);
        const float tri[]={x0,h00,z0,x1,h10,z0,x0,h01,z1, x1,h10,z0,x1,h11,z1,x0,h01,z1};
        e.terrain.insert(e.terrain.end(),tri,tri+18);
    }
}

static bool initDisplay(Engine& e){
    e.display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(e.display==EGL_NO_DISPLAY||!eglInitialize(e.display,nullptr,nullptr))return false;
    const EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
    EGLConfig config{};EGLint count=0;
    if(!eglChooseConfig(e.display,attrs,&config,1,&count)||!count)return false;
    const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    e.context=eglCreateContext(e.display,config,EGL_NO_CONTEXT,ctx);
    e.surface=eglCreateWindowSurface(e.display,config,e.app->window,nullptr);
    if(e.context==EGL_NO_CONTEXT||e.surface==EGL_NO_SURFACE||!eglMakeCurrent(e.display,e.surface,e.surface,e.context))return false;
    eglQuerySurface(e.display,e.surface,EGL_WIDTH,&e.width);eglQuerySurface(e.display,e.surface,EGL_HEIGHT,&e.height);
    e.program=makeProgram();if(!e.program)return false;
    e.mvpLoc=glGetUniformLocation(e.program,"uMVP");e.colorLoc=glGetUniformLocation(e.program,"uColor");
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);
    glViewport(0,0,e.width,e.height);buildTerrain(e);e.initialized=true;return true;
}
static void shutdownDisplay(Engine& e){
    e.initialized=false;
    if(e.display!=EGL_NO_DISPLAY){
        eglMakeCurrent(e.display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if(e.program)glDeleteProgram(e.program);
        if(e.surface!=EGL_NO_SURFACE)eglDestroySurface(e.display,e.surface);
        if(e.context!=EGL_NO_CONTEXT)eglDestroyContext(e.display,e.context);
        eglTerminate(e.display);
    }
    e.display=EGL_NO_DISPLAY;e.surface=EGL_NO_SURFACE;e.context=EGL_NO_CONTEXT;e.program=0;e.terrain.clear();
}
static void draw(Engine& e,const GLfloat* vertices,int count,const Mat4& mvp,float r,float g,float b,GLenum mode=GL_TRIANGLES){
    glUseProgram(e.program);glUniformMatrix4fv(e.mvpLoc,1,GL_FALSE,mvp.v);glUniform4f(e.colorLoc,r,g,b,1);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,vertices);
    glDrawArrays(mode,0,count);glDisableVertexAttribArray(0);
}
static void drawVector(Engine& e,const std::vector<GLfloat>& v,const Mat4& mvp,float r,float g,float b,GLenum mode){
    if(v.empty())return;
    glUseProgram(e.program);glUniformMatrix4fv(e.mvpLoc,1,GL_FALSE,mvp.v);glUniform4f(e.colorLoc,r,g,b,1);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,v.data());
    glDrawArrays(mode,0,(GLsizei)(v.size()/3));glDisableVertexAttribArray(0);
}
static Mat4 aircraftMatrix(const Engine& e){
    return multiply(translation(e.position.x,e.position.y,e.position.z),
        multiply(rotationY(e.yaw),multiply(rotationX(e.pitch),rotationZ(e.roll))));
}
static Vec3 forwardOf(const Engine& e){
    Mat4 r=multiply(rotationY(e.yaw),multiply(rotationX(e.pitch),rotationZ(e.roll)));
    return normalized({-r.v[8],-r.v[9],-r.v[10]});
}
static Vec3 upOf(const Engine& e){
    Mat4 r=multiply(rotationY(e.yaw),multiply(rotationX(e.pitch),rotationZ(e.roll)));
    return normalized({r.v[4],r.v[5],r.v[6]});
}
static void updateFlight(Engine& e,float dt){
    dt=clampf(dt,0.001f,0.04f);
    float inputRoll=-e.stickX;
    float inputPitch=-e.stickY;
    float authority=clampf(e.speed/75.0f,0.35f,1.15f);
    float targetRoll=inputRoll*1.05f;
    float targetPitch=inputPitch*0.58f;
    e.roll=smooth(e.roll,targetRoll,2.8f*authority,dt);
    e.pitch=smooth(e.pitch,targetPitch,2.2f*authority,dt);
    float turnRate=sinf(e.roll)*clampf(e.speed/100.0f,0.25f,1.6f)*0.72f;
    e.yaw+=turnRate*dt;

    float targetSpeed=e.afterburner?255.0f:75.0f+e.throttle*105.0f;
    e.speed=smooth(e.speed,targetSpeed,e.afterburner?0.85f:0.42f,dt);
    Vec3 forward=forwardOf(e);
    e.velocity=forward*e.speed;
    e.position=e.position+e.velocity*dt;
    e.position.y-=1.4f*dt;
    e.position.y=std::max(4.0f,e.position.y);
    float turnLoad=1.0f+fabsf(turnRate)*e.speed/32.0f;
    e.gForce=smooth(e.gForce,clampf(turnLoad,1.0f,8.0f),3.0f,dt);
    e.flightTime+=dt;
}
static void drawJet(Engine& e,const Mat4& vp){
    Mat4 model=aircraftMatrix(e),mvp=multiply(vp,model);
    draw(e,FUSELAGE,sizeof(FUSELAGE)/sizeof(float)/3,mvp,0.58f,0.64f,0.68f);
    draw(e,WINGS,sizeof(WINGS)/sizeof(float)/3,mvp,0.42f,0.49f,0.54f);
    draw(e,TAIL,sizeof(TAIL)/sizeof(float)/3,mvp,0.35f,0.41f,0.46f);
    draw(e,CANOPY,sizeof(CANOPY)/sizeof(float)/3,mvp,0.035f,0.16f,0.22f);
    draw(e,ENGINE_NOZZLE,sizeof(ENGINE_NOZZLE)/sizeof(float)/3,mvp,0.13f,0.15f,0.17f);
    if(e.afterburner){
        const GLfloat flame[]={-0.12f,-0.16f,1.65f,0.12f,-0.16f,1.65f,0,-0.18f,3.0f};
        draw(e,flame,3,mvp,1.0f,0.48f,0.08f);
    }
}
static void addLine(std::vector<GLfloat>& v,float x1,float y1,float x2,float y2){
    v.insert(v.end(),{x1,y1,0,x2,y2,0});
}
static void addRect(std::vector<GLfloat>& v,float x,float y,float w,float h){
    addLine(v,x,y,x+w,y);addLine(v,x+w,y,x+w,y+h);addLine(v,x+w,y+h,x,y+h);addLine(v,x,y+h,x,y);
}
static void addText(std::vector<GLfloat>& v,const char* text,float x,float y,float scale){
    auto glyph=[](char ch)->unsigned int{
        switch(ch){
            case 'S': return 0x6D; case 'P': return 0x73; case 'D': return 0x5E;
            case 'A': return 0x77; case 'L': return 0x1C; case 'T': return 0x63;
            case 'G': return 0x3D; case 'B': return 0x7C; case 'M': return 0x37;
            default: return 0;
        }
    };
    for(const char* p=text;*p;p++,x+=scale*0.82f){
        unsigned int bits=glyph(*p);
        for(int row=0;row<5;row++)for(int col=0;col<3;col++){
            int bit=row*3+col;
            if(bits&(1u<<bit)){
                float px=x+col*scale*0.18f,py=y+(4-row)*scale*0.18f;
                addLine(v,px,py,px+scale*0.12f,py);
            }
        }
    }
}
static void addDigit(std::vector<GLfloat>& v,int digit,float x,float y,float s){
    static const int masks[10]={63,6,91,79,102,109,125,7,127,111};
    const float w=s*0.55f,h=s;
    const float seg[7][4]={{x,y+h,x+w,y+h},{x+w,y+h,x+w,y+h/2},{x+w,y+h/2,x+w,y},{x,y,x+w,y},{x,y+h/2,x,y},{x,y+h,x,y+h/2},{x,y+h/2,x+w,y+h/2}};
    for(int i=0;i<7;i++)if(masks[digit%10]&(1<<i))addLine(v,seg[i][0],seg[i][1],seg[i][2],seg[i][3]);
}
static void drawHUD(Engine& e){
    std::vector<GLfloat> lines;
    // Central flight reticle and horizon ladder.
    addLine(lines,-0.035f,0, -0.012f,0);addLine(lines,0.012f,0,0.035f,0);
    addLine(lines,0,0.035f,0,0.012f);addLine(lines,0,-0.035f,0,-0.012f);
    addLine(lines,-0.14f,0.20f,-0.08f,0.20f);addLine(lines,0.08f,0.20f,0.14f,0.20f);
    addLine(lines,-0.14f,-0.20f,-0.08f,-0.20f);addLine(lines,0.08f,-0.20f,0.14f,-0.20f);
    // HUD frame, speed / altitude bars.
    addRect(lines,-0.94f,0.48f,0.24f,0.38f);
    addRect(lines,0.70f,0.48f,0.24f,0.38f);
    addRect(lines,0.70f,-0.88f,0.24f,0.25f);
    addLine(lines,-0.90f,0.56f,-0.76f,0.56f);
    addLine(lines,0.74f,0.56f,0.88f,0.56f);
    // G meter
    addRect(lines,-0.94f,-0.72f,0.24f,0.16f);
    // Afterburner button
    addRect(lines,0.69f,-0.42f,0.27f,0.22f);
    // Bank indicator
    addLine(lines,-0.20f,0.78f,0.20f,0.78f);
    addLine(lines,0,0.82f,0,0.74f);
    Mat4 ortho=identity();
    drawVector(e,lines,ortho,0.22f,1.0f,0.72f,GL_LINES);

    std::vector<GLfloat> labels;
    addText(labels,"SPD",-0.91f,0.53f,0.12f);
    addText(labels,"ALT",0.73f,0.53f,0.12f);
    addText(labels,"G",-0.91f,-0.77f,0.12f);
    addText(labels,"AB",0.77f,-0.36f,0.12f);
    drawVector(e,labels,ortho,0.22f,1.0f,0.72f,GL_LINES);

    std::vector<GLfloat> digits;
    int sp=(int)e.speed;addDigit(digits,(sp/100)%10,-0.90f,0.62f,0.12f);
    addDigit(digits,(sp/10)%10,-0.82f,0.62f,0.12f);addDigit(digits,sp%10,-0.74f,0.62f,0.12f);
    int alt=(int)(e.position.y*10.0f);addDigit(digits,(alt/100)%10,0.74f,0.62f,0.12f);
    addDigit(digits,(alt/10)%10,0.82f,0.62f,0.12f);addDigit(digits,alt%10,0.90f,0.62f,0.12f);
    int g=(int)(e.gForce*10);addDigit(digits,(g/10)%10,-0.90f,-0.69f,0.08f);addDigit(digits,g%10,-0.84f,-0.69f,0.08f);
    drawVector(e,digits,ortho,0.22f,1.0f,0.72f,GL_LINES);

    std::vector<GLfloat> throttleBar;
    addRect(throttleBar,-0.88f,0.52f,0.12f,0.025f);
    float fill=clampf((e.speed-50.0f)/210.0f,0,1);
    addLine(throttleBar,-0.88f,0.535f,-0.88f+0.12f*fill,0.535f);
    if(e.afterburner){addLine(throttleBar,0.73f,-0.31f,0.92f,-0.31f);}
    drawVector(e,throttleBar,ortho,1.0f,0.62f,0.16f,GL_LINES);
}
static void render(Engine& e,float dt){
    if(!e.initialized)return;
    updateFlight(e,dt);
    Vec3 forward=forwardOf(e),up=upOf(e);
    Vec3 desiredCamera=e.position-forward*13.0f+up*4.0f;
    e.cameraPosition=e.cameraPosition+(desiredCamera-e.cameraPosition)*(1.0f-expf(-4.2f*dt));
    Vec3 target=e.position+forward*5.0f;
    Mat4 view=lookAt(e.cameraPosition,target,up);
    Mat4 proj=perspective(62.0f*DEG,(float)e.width/(float)e.height,0.1f,700.0f);
    Mat4 vp=multiply(proj,view);

    glViewport(0,0,e.width,e.height);
    glClearColor(0.34f,0.68f,0.88f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    // Ocean plane.
    const GLfloat ocean[]={-260,-7,-260,260,-7,-260,-260,-7,260,260,-7,-260,260,-7,260,-260,-7,260};
    draw(e,ocean,6,vp,0.08f,0.34f,0.48f);
    drawVector(e,e.terrain,vp,0.25f,0.39f,0.23f,GL_TRIANGLES);
    // Distant simple cloud bands.
    const GLfloat clouds[]={
      -150,48,-110,-110,48,-110,-130,48,-70, -110,48,-110,-90,48,-70,-130,48,-70,
       80,55,-170,130,55,-170,100,55,-130, 130,55,-170,150,55,-130,100,55,-130,
      -40,42,110,10,42,110,-20,42,145, 10,42,110,30,42,145,-20,42,145
    };
    draw(e,clouds,18,vp,0.88f,0.93f,0.96f);
    drawJet(e,vp);
    glDisable(GL_DEPTH_TEST);drawHUD(e);glEnable(GL_DEPTH_TEST);
    eglSwapBuffers(e.display,e.surface);
}

static int32_t onInput(android_app* app,AInputEvent* event){
    auto* e=static_cast<Engine*>(app->userData);
    if(!e||AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION)return 0;
    int action=AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;
    float x=AMotionEvent_getX(event,0),y=AMotionEvent_getY(event,0);
    if(action==AMOTION_EVENT_ACTION_DOWN||action==AMOTION_EVENT_ACTION_POINTER_DOWN){
        if(x>e->width*0.68f&&y>e->height*0.55f){e->afterburner=true;}
        else{e->touching=true;e->anchorX=x;e->anchorY=y;e->stickX=e->stickY=0;}
    }else if(action==AMOTION_EVENT_ACTION_MOVE&&e->touching){
        float scale=(float)std::min(e->width,e->height)*0.27f;
        e->stickX=clampf((x-e->anchorX)/scale,-1,1);
        e->stickY=clampf((y-e->anchorY)/scale,-1,1);
    }else if(action==AMOTION_EVENT_ACTION_UP||action==AMOTION_EVENT_ACTION_POINTER_UP||action==AMOTION_EVENT_ACTION_CANCEL){
        e->touching=false;e->stickX=e->stickY=0;e->afterburner=false;
    }
    return 1;
}
static void onAppCmd(android_app* app,int32_t cmd){
    auto* e=static_cast<Engine*>(app->userData);if(!e)return;
    switch(cmd){
        case APP_CMD_INIT_WINDOW:if(app->window&&!e->initialized&&!initDisplay(*e))LOGE("EGL init failed");break;
        case APP_CMD_TERM_WINDOW:shutdownDisplay(*e);break;
        case APP_CMD_GAINED_FOCUS:break;
        default:break;
    }
}
void android_main(android_app* app){
    app_dummy();Engine engine{};engine.app=app;app->userData=&engine;app->onAppCmd=onAppCmd;app->onInputEvent=onInput;
    int64_t previous=0;
    while(true){
        int events=0;android_poll_source* source=nullptr;
        int timeout=engine.initialized?0:-1;
        while(ALooper_pollAll(timeout,nullptr,&events,reinterpret_cast<void**>(&source))>=0){
            if(source)source->process(app,source);
            if(app->destroyRequested){shutdownDisplay(engine);return;}
        }
        if(engine.initialized){
            timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
            int64_t current=(int64_t)now.tv_sec*1000000000LL+now.tv_nsec;
            float dt=previous?((current-previous)/1000000000.0f):(1.0f/60.0f);previous=current;
            render(engine,dt);
        }
    }
}
