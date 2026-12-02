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
#include <cstdint>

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

struct Missile {
    Vec3 position{}, velocity{};
    bool active=false;
    float age=0;
};
struct Flare {
    Vec3 position{}, velocity{};
    float age=0;
    bool active=false;
};
struct Engine {
    android_app* app=nullptr;
    EGLDisplay display=EGL_NO_DISPLAY; EGLSurface surface=EGL_NO_SURFACE; EGLContext context=EGL_NO_CONTEXT;
    GLuint program=0; GLint mvpLoc=-1,colorLoc=-1; int width=1,height=1; bool initialized=false;
    bool afterburner=false;
    bool settingsOpen=false,infoOpen=false,crashed=false,landingGearDown=true;
    int flightPointer=-1,afterburnerPointer=-1;
    int fovIndex=1;
    const float fovOptions[4]={50.0f,62.0f,75.0f,88.0f};
    float crashFlash=0;
    float flightAnchorX=0,flightAnchorY=0;
    float stickX=0,stickY=0;
    Vec3 position{0,-11.0f,0}, velocity{0,0,0};
    float pitch=0,roll=0,yaw=0,speed=0,throttle=0.58f,gForce=1,flightTime=0;
    Vec3 cameraPosition{0,117,23};
    float terrainCenterX=0,terrainCenterZ=0;
    Vec3 targetPosition{0,24,-180};
    bool targetAlive=true,lockAcquired=false;
    float lockProgress=0,lockDistance=0;
    int missiles=4,flares=6;
    float flareCooldown=0,enemyMissileTimer=8.0f,warningPulse=0;
    Missile playerMissiles[4]{};
    Missile enemyMissile{};
    Flare flareDecoys[12]{};
    std::vector<GLfloat> terrain;
};

static float terrainHeight(float x,float z){
    float da=sqrtf((x+170)*(x+170)+(z+110)*(z+110));
    float db=sqrtf((x-230)*(x-230)+(z-190)*(z-190));
    float ha=std::max(0.0f,1.0f-da/260.0f),hb=std::max(0.0f,1.0f-db/210.0f);
    float rolling=2.2f*sinf(x*0.012f)*cosf(z*0.010f)+1.5f*sinf((x+z)*0.018f);
    return -18.0f+rolling+ha*ha*34.0f+hb*hb*25.0f;
}
static void buildTerrain(Engine& e){
    // Rolling green terrain is regenerated around the aircraft during long flights.
    const int cells=100;
    const float step=18.0f,half=cells*step*0.5f;
    e.terrainCenterX=e.position.x;e.terrainCenterZ=e.position.z;
    const float startX=e.terrainCenterX-half,startZ=e.terrainCenterZ-half;
    auto heightAt=[](float x,float z){return terrainHeight(x,z);};
    e.terrain.clear();e.terrain.reserve(cells*cells*18);
    for(int z=0;z<cells;z++)for(int x=0;x<cells;x++){
        float x0=startX+x*step,z0=startZ+z*step,x1=x0+step,z1=z0+step;
        float h00=heightAt(x0,z0),h10=heightAt(x1,z0),h01=heightAt(x0,z1),h11=heightAt(x1,z1);
        const float tri[]={x0,h00,z0,x1,h10,z0,x0,h01,z1,x1,h10,z0,x1,h11,z1,x0,h01,z1};
        e.terrain.insert(e.terrain.end(),tri,tri+18);
    }
}

static bool initDisplay(Engine& e){
    auto fail=[&](const char* stage){
        EGLint err=eglGetError();
        LOGE("EGL init failed at %s (error 0x%x)",stage,(unsigned int)err);
        if(e.display!=EGL_NO_DISPLAY){
            if(e.surface!=EGL_NO_SURFACE)eglDestroySurface(e.display,e.surface);
            if(e.context!=EGL_NO_CONTEXT)eglDestroyContext(e.display,e.context);
            eglTerminate(e.display);
        }
        e.display=EGL_NO_DISPLAY;e.surface=EGL_NO_SURFACE;e.context=EGL_NO_CONTEXT;
        e.program=0;e.initialized=false;
        return false;
    };
    e.display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(e.display==EGL_NO_DISPLAY)return fail("eglGetDisplay");
    if(!eglInitialize(e.display,nullptr,nullptr))return fail("eglInitialize");
    const EGLint preferred[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
    const EGLint fallback[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
        EGL_RED_SIZE,5,EGL_GREEN_SIZE,6,EGL_BLUE_SIZE,5,EGL_DEPTH_SIZE,16,EGL_NONE};
    EGLConfig configs[32]{};EGLint count=0;EGLConfig config=nullptr;
    if(eglChooseConfig(e.display,preferred,configs,32,&count)&&count>0)config=configs[0];
    if(!config&&eglChooseConfig(e.display,fallback,configs,32,&count)&&count>0)config=configs[0];
    if(!config)return fail("eglChooseConfig");
    EGLint nativeFormat=0;
    if(!eglGetConfigAttrib(e.display,config,EGL_NATIVE_VISUAL_ID,&nativeFormat))return fail("eglGetConfigAttrib");
    if(e.app&&e.app->window){
        int32_t result=ANativeWindow_setBuffersGeometry(e.app->window,0,0,nativeFormat);
        if(result!=0)LOGE("ANativeWindow_setBuffersGeometry returned %d",result);
    }
    const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    e.context=eglCreateContext(e.display,config,EGL_NO_CONTEXT,ctx);
    if(e.context==EGL_NO_CONTEXT)return fail("eglCreateContext");
    e.surface=eglCreateWindowSurface(e.display,config,e.app->window,nullptr);
    if(e.surface==EGL_NO_SURFACE)return fail("eglCreateWindowSurface");
    if(!eglMakeCurrent(e.display,e.surface,e.surface,e.context))return fail("eglMakeCurrent");
    eglQuerySurface(e.display,e.surface,EGL_WIDTH,&e.width);
    eglQuerySurface(e.display,e.surface,EGL_HEIGHT,&e.height);
    if(e.width<=0||e.height<=0)return fail("invalid surface size");
    e.program=makeProgram();
    if(!e.program)return fail("shader program");
    e.mvpLoc=glGetUniformLocation(e.program,"uMVP");
    e.colorLoc=glGetUniformLocation(e.program,"uColor");
    if(e.mvpLoc<0||e.colorLoc<0)return fail("shader uniforms");
    eglSwapInterval(e.display,1);
    glViewport(0,0,e.width,e.height);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);
    glClearColor(0.34f,0.68f,0.88f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if(!eglSwapBuffers(e.display,e.surface))return fail("initial eglSwapBuffers");
    buildTerrain(e);e.initialized=true;
    LOGE("Renderer ready: %dx%d, GLES2",e.width,e.height);
    return true;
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
    if(e.crashed){e.afterburner=false;e.speed=0;e.velocity={0,0,0};e.crashFlash+=dt;return;}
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
    if(!e.crashed){
        e.position.x+=e.velocity.x*dt;
        e.position.z+=e.velocity.z*dt;
        if(e.speed>58.0f)e.position.y+=forward.y*e.speed*dt;
        float ground=terrainHeight(e.position.x,e.position.z);
        if(e.position.y<ground+2.6f){
            if(e.position.z>-520.0f&&e.position.z<520.0f&&fabsf(e.position.x)<17.0f&&e.landingGearDown&&e.speed<95.0f){
                e.position.y=ground+4.0f;e.pitch=0;e.roll=0;e.speed=smooth(e.speed,0.0f,1.5f,dt);
            }else{e.crashed=true;e.afterburner=false;e.speed=0;e.crashFlash=0;}
        }
    }
    float turnLoad=1.0f+fabsf(turnRate)*e.speed/32.0f;
    e.gForce=smooth(e.gForce,clampf(turnLoad,1.0f,8.0f),3.0f,dt);
    e.flightTime+=dt;
    if(e.crashed)e.crashFlash+=dt;
    e.flareCooldown=std::max(0.0f,e.flareCooldown-dt);
    e.warningPulse+=dt;
    // A training target stays ahead and slightly offset from the player's flight path.
    Vec3 right=normalized(cross(forward,upOf(e)));
    e.targetPosition=e.position+forward*185.0f+right*24.0f+Vec3{0,8.0f+sinf(e.flightTime*0.8f)*7.0f,0};
    Vec3 toTarget=normalized(e.targetPosition-e.position);
    float alignment=dot(forward,toTarget);
    e.lockDistance=sqrtf(dot(e.targetPosition-e.position,e.targetPosition-e.position));
    bool inRange=e.targetAlive&&e.lockDistance<240.0f&&alignment>0.988f;
    if(inRange)e.lockProgress=std::min(1.0f,e.lockProgress+dt/1.45f);
    else e.lockProgress=std::max(0.0f,e.lockProgress-dt*0.8f);
    e.lockAcquired=e.lockProgress>=0.999f;

    for(auto& m:e.playerMissiles)if(m.active){
        m.age+=dt;
        Vec3 desired=normalized(e.targetPosition-m.position);
        Vec3 current=normalized(m.velocity);
        Vec3 guided=normalized(current*0.90f+desired*0.10f);
        m.velocity=guided*145.0f;m.position=m.position+m.velocity*dt;
        Vec3 delta=e.targetPosition-m.position;
        if(dot(delta,delta)<100.0f){m.active=false;e.targetAlive=false;}
        if(m.age>8.0f)m.active=false;
    }
    for(auto& f:e.flareDecoys)if(f.active){
        f.age+=dt;f.position=f.position+f.velocity*dt;f.velocity.y-=2.0f*dt;
        if(f.age>3.0f)f.active=false;
    }
    if(!e.enemyMissile.active){
        e.enemyMissileTimer-=dt;
        if(e.enemyMissileTimer<=0.0f){
            Vec3 enemyStart=e.position-forward*95.0f+Vec3{0,18,0};
            e.enemyMissile={enemyStart,normalized(e.position-enemyStart)*95.0f,true,0};
            e.enemyMissileTimer=19.0f;
        }
    }else{
        e.enemyMissile.age+=dt;
        Vec3 aim=e.position;
        bool distracted=false;
        for(const auto& f:e.flareDecoys)if(f.active&&f.age<1.8f){
            Vec3 d=f.position-e.enemyMissile.position;
            if(dot(d,d)<3600.0f){aim=f.position;distracted=true;break;}
        }
        Vec3 desired=normalized(aim-e.enemyMissile.position);
        Vec3 current=normalized(e.enemyMissile.velocity);
        e.enemyMissile.velocity=normalized(current*0.92f+desired*0.08f)*(distracted?78.0f:112.0f);
        e.enemyMissile.position=e.enemyMissile.position+e.enemyMissile.velocity*dt;
        Vec3 danger=e.position-e.enemyMissile.position;
        if(dot(danger,danger)<36.0f||e.enemyMissile.age>9.0f)e.enemyMissile.active=false;
    }
}
static void drawTargetAndWeapons(Engine& e,const Mat4& vp){
    if(e.targetAlive){
        Mat4 target=translation(e.targetPosition.x,e.targetPosition.y,e.targetPosition.z);
        const GLfloat body[]={0,0,-3, -0.35f,-0.12f,1.5f, 0.35f,-0.12f,1.5f,
            0,0.15f,-2, 0,0,-3, 0.35f,-0.12f,1.5f,
            -0.18f,0,0, -2.0f,-0.04f,1.0f, -0.2f,-0.05f,0.8f,
            0.18f,0,0, 0.2f,-0.05f,0.8f, 2.0f,-0.04f,1.0f};
        draw(e,body,sizeof(body)/sizeof(float)/3,multiply(vp,target),0.72f,0.22f,0.18f);
    }
    const GLfloat missileShape[]={-0.07f,0,-1.2f,0.07f,0,-1.2f,0,0,1.5f,
        -0.07f,0,-1.2f,0,0,1.5f,0,0.08f,-0.4f};
    for(const auto& m:e.playerMissiles)if(m.active){
        float yaw=atan2f(-m.velocity.x,-m.velocity.z);
        float pitch=atan2f(m.velocity.y,sqrtf(m.velocity.x*m.velocity.x+m.velocity.z*m.velocity.z));
        Mat4 model=multiply(translation(m.position.x,m.position.y,m.position.z),multiply(rotationY(yaw),rotationX(pitch)));
        draw(e,missileShape,6,multiply(vp,model),1.0f,0.68f,0.18f);
    }
    if(e.enemyMissile.active){
        Mat4 model=translation(e.enemyMissile.position.x,e.enemyMissile.position.y,e.enemyMissile.position.z);
        draw(e,missileShape,6,multiply(vp,model),1.0f,0.18f,0.12f);
    }
    const GLfloat flareShape[]={0,0,0,0.35f,0.1f,0.1f,-0.15f,0.3f,0.1f};
    for(const auto& f:e.flareDecoys)if(f.active){
        Mat4 model=translation(f.position.x,f.position.y,f.position.z);
        draw(e,flareShape,3,multiply(vp,model),1.0f,0.75f,0.18f);
    }
}
static void drawJet(Engine& e,const Mat4& vp){
    Mat4 model=aircraftMatrix(e),mvp=multiply(vp,model);
    draw(e,FUSELAGE,sizeof(FUSELAGE)/sizeof(float)/3,mvp,0.58f,0.64f,0.68f);
    draw(e,WINGS,sizeof(WINGS)/sizeof(float)/3,mvp,0.42f,0.49f,0.54f);
    draw(e,TAIL,sizeof(TAIL)/sizeof(float)/3,mvp,0.35f,0.41f,0.46f);
    draw(e,CANOPY,sizeof(CANOPY)/sizeof(float)/3,mvp,0.035f,0.16f,0.22f);
    draw(e,ENGINE_NOZZLE,sizeof(ENGINE_NOZZLE)/sizeof(float)/3,mvp,0.13f,0.15f,0.17f);
    if(e.landingGearDown){
        const GLfloat gear[]={-0.12f,-0.12f,-0.2f,-0.12f,-1.05f,-0.2f,-0.34f,-1.05f,-0.2f,
            0.12f,-0.12f,-0.2f,0.12f,-1.05f,-0.2f,0.34f,-1.05f,-0.2f,
            0,-0.10f,1.15f,0,-0.95f,1.15f,0.18f,-0.95f,1.15f};
        draw(e,gear,9,mvp,0.12f,0.13f,0.14f);
    }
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
static void addCircle(std::vector<GLfloat>& v,float cx,float cy,float radius){
    for(int i=0;i<32;i++){
        float a=(float)i*2.0f*PI/32.0f,b=(float)(i+1)*2.0f*PI/32.0f;
        addLine(v,cx+cosf(a)*radius,cy+sinf(a)*radius,cx+cosf(b)*radius,cy+sinf(b)*radius);
    }
}
// Compact 5x7 vector font. Each row is five pixels encoded as '1'/'0'.
static void addText(std::vector<GLfloat>& v,const char* text,float x,float y,float scale){
    auto glyph=[](char ch)->const char*{
        switch(ch){
            case 'A': return "01110""10001""10001""11111""10001""10001""10001";
            case 'B': return "11110""10001""10001""11110""10001""10001""11110";
            case 'C': return "01111""10000""10000""10000""10000""10000""01111";
            case 'D': return "11110""10001""10001""10001""10001""10001""11110";
            case 'E': return "11111""10000""10000""11110""10000""10000""11111";
            case 'F': return "11111""10000""10000""11110""10000""10000""10000";
            case 'G': return "01111""10000""10000""10111""10001""10001""01111";
            case 'H': return "10001""10001""10001""11111""10001""10001""10001";
            case 'I': return "11111""00100""00100""00100""00100""00100""11111";
            case 'J': return "00111""00010""00010""00010""10010""10010""01100";
            case 'K': return "10001""10010""10100""11000""10100""10010""10001";
            case 'L': return "10000""10000""10000""10000""10000""10000""11111";
            case 'M': return "10001""11011""10101""10101""10001""10001""10001";
            case 'N': return "10001""11001""10101""10011""10001""10001""10001";
            case 'O': return "01110""10001""10001""10001""10001""10001""01110";
            case 'P': return "11110""10001""10001""11110""10000""10000""10000";
            case 'Q': return "01110""10001""10001""10001""10101""10010""01101";
            case 'R': return "11110""10001""10001""11110""10100""10010""10001";
            case 'S': return "01111""10000""10000""01110""00001""00001""11110";
            case 'T': return "11111""00100""00100""00100""00100""00100""00100";
            case 'U': return "10001""10001""10001""10001""10001""10001""01110";
            case 'V': return "10001""10001""10001""10001""10001""01010""00100";
            case 'W': return "10001""10001""10001""10101""10101""10101""01010";
            case 'X': return "10001""10001""01010""00100""01010""10001""10001";
            case 'Y': return "10001""10001""01010""00100""00100""00100""00100";
            case 'Z': return "11111""00001""00010""00100""01000""10000""11111";
            case '%': return "11001""11010""00100""01000""10110""00110""00000";
            case '-': return "00000""00000""00000""11111""00000""00000""00000";
            default: return nullptr;
        }
    };
    for(const char* p=text;*p;p++,x+=scale*0.78f){
        if(*p==' ') continue;
        const char* bits=glyph(*p);
        if(!bits) continue;
        for(int row=0;row<7;row++)for(int col=0;col<5;col++){
            if(bits[row*5+col]=='1'){
                float px=x+col*scale*0.12f;
                float py=y+(6-row)*scale*0.12f;
                addLine(v,px,py,px+scale*0.095f,py);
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
    // Weapon controls and camera-look hint zones.
    addRect(lines,0.69f,-0.42f,0.27f,0.22f); // afterburner
    addRect(lines,-0.96f,-0.42f,0.25f,0.22f); // missile
    addRect(lines,-0.96f,-0.70f,0.25f,0.20f); // flares
    // Direct touch steering has no joystick or separate camera zone.
    addLine(lines,-0.30f,0.86f,0.30f,0.86f);
    addRect(lines,0.43f,-0.89f,0.22f,0.20f);
    addRect(lines,0.69f,-0.89f,0.25f,0.20f);
    addRect(lines,0.69f,-0.62f,0.25f,0.19f);
    addRect(lines,-0.94f,0.82f,0.24f,0.12f); // settings
    addRect(lines,0.40f,0.82f,0.25f,0.12f); // HUD help
    addRect(lines,-0.65f,-0.89f,0.25f,0.20f); // landing gear
    // Lock progress brackets around the central sight.
    if(e.lockProgress>0.01f){
        float w=0.12f+0.08f*e.lockProgress;
        addLine(lines,-w,0.13f,-w+0.04f,0.13f);addLine(lines,-w,0.13f,-w,0.09f);
        addLine(lines,w,0.13f,w-0.04f,0.13f);addLine(lines,w,0.13f,w,0.09f);
        addLine(lines,-w,-0.13f,-w+0.04f,-0.13f);addLine(lines,-w,-0.13f,-w,-0.09f);
        addLine(lines,w,-0.13f,w-0.04f,-0.13f);addLine(lines,w,-0.13f,w,-0.09f);
    }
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
    addText(labels,"MSL",-0.94f,-0.36f,0.10f);
    addText(labels,"FLR",-0.94f,-0.65f,0.10f);
    addText(labels,"DRAG TO FLY",-0.31f,0.88f,0.075f);
    addText(labels,"KMH",-0.90f,0.48f,0.075f);
    addText(labels,"M",0.74f,0.48f,0.075f);
    addText(labels,"RNG",0.74f,0.38f,0.075f);
    addText(labels,"FIRE",0.47f,-0.84f,0.075f);
    addText(labels,"BOOST",0.72f,-0.84f,0.075f);
    addText(labels,"FLARE",0.72f,-0.57f,0.075f);
    addText(labels,"SET", -0.90f,0.85f,0.075f);
    addText(labels,"INFO",0.43f,0.85f,0.075f);
    addText(labels,"PCT",0.72f,-0.025f,0.075f);
    addText(labels,e.landingGearDown?"DOWN":"UP",-0.62f,-0.76f,0.055f);
    addText(labels,"GEAR",-0.63f,-0.84f,0.075f);
    drawVector(e,labels,ortho,0.22f,1.0f,0.72f,GL_LINES);

    std::vector<GLfloat> digits;
    int sp=(int)(e.speed*3.6f);addDigit(digits,(sp/100)%10,-0.90f,0.62f,0.12f);
    addDigit(digits,(sp/10)%10,-0.82f,0.62f,0.12f);addDigit(digits,sp%10,-0.74f,0.62f,0.12f);
    int alt=(int)(std::max(0.0f,e.position.y-terrainHeight(e.position.x,e.position.z))*10.0f);addDigit(digits,(alt/100)%10,0.74f,0.62f,0.12f);
    addDigit(digits,(alt/10)%10,0.82f,0.62f,0.12f);addDigit(digits,alt%10,0.90f,0.62f,0.12f);
    int g=(int)(e.gForce*10);addDigit(digits,(g/10)%10,-0.90f,-0.69f,0.08f);addDigit(digits,g%10,-0.84f,-0.69f,0.08f);
    drawVector(e,digits,ortho,0.22f,1.0f,0.72f,GL_LINES);

    std::vector<GLfloat> throttleBar;
    addRect(throttleBar,-0.88f,0.52f,0.12f,0.025f);
    float fill=clampf((e.speed-50.0f)/210.0f,0,1);
    addLine(throttleBar,-0.88f,0.535f,-0.88f+0.12f*fill,0.535f);
    addRect(throttleBar,0.70f,-0.24f,0.24f,0.045f);
    addLine(throttleBar,0.705f,-0.218f,0.705f+0.23f*clampf(e.speed/255.0f,0,1),-0.218f);
    if(e.afterburner){addLine(throttleBar,0.73f,-0.31f,0.92f,-0.31f);}
    drawVector(e,throttleBar,ortho,1.0f,0.62f,0.16f,GL_LINES);

    std::vector<GLfloat> weaponDigits;
    addDigit(weaponDigits,e.missiles%10,-0.88f,-0.34f,0.09f);
    addDigit(weaponDigits,e.flares%10,-0.88f,-0.62f,0.09f);
    drawVector(e,weaponDigits,ortho,1.0f,0.72f,0.22f,GL_LINES);
    std::vector<GLfloat> percentDigits;
    int speedPct=(int)clampf(e.speed/255.0f*100.0f,0,100);
    addDigit(percentDigits,(speedPct/100)%10,0.72f,-0.14f,0.075f);
    addDigit(percentDigits,(speedPct/10)%10,0.78f,-0.14f,0.075f);
    addDigit(percentDigits,speedPct%10,0.84f,-0.14f,0.075f);
    drawVector(e,percentDigits,ortho,1.0f,0.72f,0.22f,GL_LINES);
    std::vector<GLfloat> rangeBox;addRect(rangeBox,0.70f,0.18f,0.24f,0.15f);
    int range=(int)(e.lockDistance/10.0f);
    addDigit(rangeBox,(range/100)%10,0.73f,0.21f,0.075f);
    addDigit(rangeBox,(range/10)%10,0.78f,0.21f,0.075f);
    addDigit(rangeBox,range%10,0.83f,0.21f,0.075f);
    drawVector(e,rangeBox,ortho,0.22f,1.0f,0.72f,GL_LINES);
    if(e.lockAcquired){
        std::vector<GLfloat> locked;addRect(locked,-0.20f,0.25f,0.40f,0.08f);
        addText(locked,"LOCK",-0.15f,0.27f,0.09f);
        drawVector(e,locked,ortho,1.0f,0.18f,0.12f,GL_LINES);
    } else if(e.targetAlive&&e.lockProgress>0.02f){
        std::vector<GLfloat> locking;addText(locking,"LOCKING",-0.18f,0.27f,0.07f);
        drawVector(e,locking,ortho,1.0f,0.72f,0.18f,GL_LINES);
    }
    if(e.settingsOpen){
        std::vector<GLfloat> panel;addRect(panel,-0.48f,0.12f,0.96f,0.55f);
        addText(panel,"SETTINGS",-0.26f,0.57f,0.10f);
        addText(panel,"FOV",-0.30f,0.40f,0.10f);
        addText(panel,"TAP TO CHANGE",-0.36f,0.22f,0.075f);
        drawVector(e,panel,ortho,0.95f,0.95f,0.95f,GL_LINES);
        std::vector<GLfloat> fovDigits;int fov=(int)e.fovOptions[e.fovIndex];
        addDigit(fovDigits,(fov/100)%10,-0.02f,0.38f,0.12f);
        addDigit(fovDigits,(fov/10)%10,0.06f,0.38f,0.12f);
        addDigit(fovDigits,fov%10,0.14f,0.38f,0.12f);
        drawVector(e,fovDigits,ortho,0.95f,0.95f,0.95f,GL_LINES);
    }
    if(e.infoOpen){
        std::vector<GLfloat> help;addRect(help,-0.58f,-0.62f,1.16f,1.19f);
        addText(help,"HUD GUIDE",-0.25f,0.49f,0.10f);
        addText(help,"SPD SPEED KMH",-0.48f,0.32f,0.065f);
        addText(help,"PCT SPEED PERCENT",-0.48f,0.20f,0.060f);
        addText(help,"ALT HEIGHT METRES",-0.48f,0.08f,0.060f);
        addText(help,"G TURN LOAD",-0.48f,-0.04f,0.065f);
        addText(help,"MSL MISSILES",-0.48f,-0.16f,0.065f);
        addText(help,"FLR FLARES",-0.48f,-0.28f,0.065f);
        addText(help,"RNG TARGET RANGE",-0.48f,-0.40f,0.060f);
        addText(help,"AB AFTERBURNER",-0.48f,-0.51f,0.060f);
        drawVector(e,help,ortho,0.92f,1.0f,0.78f,GL_LINES);
    }
    if(e.crashed){
        std::vector<GLfloat> crash;addRect(crash,-0.40f,-0.12f,0.80f,0.30f);
        addText(crash,"CRASH",-0.22f,0.08f,0.13f);
        addText(crash,"TAP TO RESTART",-0.34f,-0.04f,0.075f);
        drawVector(e,crash,ortho,1.0f,0.16f,0.12f,GL_LINES);
    }
    if(e.enemyMissile.active){
        std::vector<GLfloat> warning;
        float pulse=0.72f+0.28f*sinf(e.warningPulse*9.0f);
        addRect(warning,-0.18f,0.72f,0.36f,0.12f);
        addText(warning,"WARN",-0.14f,0.75f,0.08f);
        drawVector(e,warning,ortho,1.0f,pulse*0.22f,0.08f,GL_LINES);
    }
}
static void render(Engine& e,float dt){
    if(!e.initialized)return;
    updateFlight(e,dt);
    Vec3 forward=forwardOf(e),up=upOf(e);
    if(fabsf(e.position.x-e.terrainCenterX)>220.0f||fabsf(e.position.z-e.terrainCenterZ)>220.0f)buildTerrain(e);
    // The chase camera follows the aircraft's heading, pitch and bank automatically.
    Vec3 desiredCamera=e.position-forward*24.0f+up*7.5f;
    e.cameraPosition=e.cameraPosition+(desiredCamera-e.cameraPosition)*(1.0f-expf(-4.8f*dt));
    Vec3 target=e.position+forward*15.0f+up*1.2f;
    Mat4 view=lookAt(e.cameraPosition,target,up);
    Mat4 proj=perspective(e.fovOptions[e.fovIndex]*DEG,(float)e.width/(float)e.height,0.1f,1800.0f);
    Mat4 vp=multiply(proj,view);

    glViewport(0,0,e.width,e.height);
    glClearColor(0.38f,0.70f,0.96f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    // Continuous green ground plane under a large rolling green landscape.
    const GLfloat ground[]={-12000,-25,-12000,12000,-25,-12000,-12000,-25,12000,
        12000,-25,-12000,12000,-25,12000,-12000,-25,12000};
    draw(e,ground,6,vp,0.16f,0.42f,0.12f);
    drawVector(e,e.terrain,vp,0.25f,0.58f,0.19f,GL_TRIANGLES);
    // Long runway and centre markings for a visible take-off/landing starting point.
    const GLfloat runway[]={-17,-15.2f,-560,17,-15.2f,-560,-17,-15.2f,560,
        17,-15.2f,-560,17,-15.2f,560,-17,-15.2f,560};
    draw(e,runway,6,vp,0.19f,0.20f,0.22f);
    std::vector<GLfloat> runwayMarks;
    for(int z=-520;z<540;z+=45){
        const GLfloat mark[]={-0.65f,-15.05f,(float)z,0.65f,-15.05f,(float)z,
            -0.65f,-15.05f,(float)z+20,0.65f,-15.05f,(float)z+20};
        runwayMarks.insert(runwayMarks.end(),mark,mark+12);
    }
    drawVector(e,runwayMarks,vp,0.92f,0.92f,0.82f,GL_LINES);
    // Cloud bands move with the aircraft so the sky remains populated during flight.
    const GLfloat clouds[]={
      -260,150,-220,-210,150,-220,-240,150,-170,-210,150,-220,-180,150,-170,-240,150,-170,
       120,165,-280,180,165,-280,145,165,-220,180,165,-280,215,165,-220,145,165,-220,
      -80,142,190,-25,142,190,-55,142,255,-25,142,190,15,142,255,-55,142,255
    };
    Mat4 cloudTransform=multiply(vp,translation(e.position.x,0,e.position.z));
    draw(e,clouds,18,cloudTransform,0.94f,0.97f,1.0f);
    drawTargetAndWeapons(e,vp);
    drawJet(e,vp);
    glDisable(GL_DEPTH_TEST);drawHUD(e);glEnable(GL_DEPTH_TEST);
    if(!eglSwapBuffers(e.display,e.surface))LOGE("eglSwapBuffers failed: 0x%x",(unsigned int)eglGetError());
}

static int findPointerIndex(AInputEvent* event,int pointerId){
    for(size_t i=0;i<AMotionEvent_getPointerCount(event);++i)
        if(AMotionEvent_getPointerId(event,i)==pointerId)return (int)i;
    return -1;
}
static void firePlayerMissile(Engine& e){
    if(!e.lockAcquired||e.missiles<=0||!e.targetAlive)return;
    for(auto& m:e.playerMissiles)if(!m.active){
        Vec3 f=forwardOf(e);
        m={e.position+f*3.5f,f*145.0f,true,0};
        --e.missiles;e.lockProgress=0;e.lockAcquired=false;return;
    }
}
static void deployFlares(Engine& e){
    if(e.flares<=0||e.flareCooldown>0.0f)return;
    Vec3 up=upOf(e),right=normalized(cross(forwardOf(e),up));
    int emitted=0;
    for(auto& f:e.flareDecoys)if(!f.active&&emitted<3){
        float side=(emitted-1)*1.4f;
        f={e.position-right*side-up*0.8f, e.velocity*0.25f+right*(side*2.0f)+up*(3.0f+emitted),0,true};
        ++emitted;
    }
    if(emitted){--e.flares;e.flareCooldown=1.0f;}
}
static int32_t onInput(android_app* app,AInputEvent* event){
    auto* e=static_cast<Engine*>(app->userData);
    if(!e||AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION)return 0;
    int action=AMotionEvent_getAction(event),masked=action&AMOTION_EVENT_ACTION_MASK;
    int index=(action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    if(masked==AMOTION_EVENT_ACTION_DOWN||masked==AMOTION_EVENT_ACTION_POINTER_DOWN){
        int id=AMotionEvent_getPointerId(event,index);
        float x=AMotionEvent_getX(event,index),y=AMotionEvent_getY(event,index);
        // Only the three action buttons have fixed zones. The rest of the screen steers the jet.
        float nx=x/(float)e->width,ny=y/(float)e->height;
        if(e->crashed){e->crashed=false;e->landingGearDown=true;e->position={0,-11.0f,0};e->velocity={0,0,0};e->pitch=e->roll=e->yaw=0;e->speed=0;e->flightTime=0;e->targetAlive=true;e->targetPosition={0,24,-180};e->lockProgress=0;e->enemyMissile.active=false;return 1;}
        if(nx<0.18f&&ny<0.13f){e->settingsOpen=!e->settingsOpen;e->infoOpen=false;return 1;}
        if(nx>0.68f&&nx<0.84f&&ny<0.15f){e->infoOpen=!e->infoOpen;e->settingsOpen=false;return 1;}
        if(e->settingsOpen){e->fovIndex=(e->fovIndex+1)%4;return 1;}
        if(e->infoOpen){e->infoOpen=false;return 1;}
        if(nx>0.15f&&nx<0.33f&&ny>0.80f){e->landingGearDown=!e->landingGearDown;return 1;}
        if(y>e->height*0.84f&&x>e->width*0.84f){e->afterburnerPointer=id;e->afterburner=true;return 1;}
        if(y>e->height*0.84f&&x>e->width*0.70f&&x<e->width*0.84f){firePlayerMissile(*e);return 1;}
        if(y>e->height*0.71f&&y<=e->height*0.84f&&x>e->width*0.84f){deployFlares(*e);return 1;}
        if(e->flightPointer<0){e->flightPointer=id;e->flightAnchorX=x;e->flightAnchorY=y;e->stickX=e->stickY=0;}
        return 1;
    }
    if(masked==AMOTION_EVENT_ACTION_MOVE){
        if(e->settingsOpen)return 1;
        if(e->flightPointer>=0){
            int i=findPointerIndex(event,e->flightPointer);
            if(i>=0){
                float x=AMotionEvent_getX(event,i),y=AMotionEvent_getY(event,i);
                float scale=(float)std::min(e->width,e->height)*0.34f;
                e->stickX=clampf((x-e->flightAnchorX)/scale,-1.0f,1.0f);
                e->stickY=clampf((y-e->flightAnchorY)/scale,-1.0f,1.0f);
            }
        }
        return 1;
    }
    if(masked==AMOTION_EVENT_ACTION_UP||masked==AMOTION_EVENT_ACTION_POINTER_UP||masked==AMOTION_EVENT_ACTION_CANCEL){
        int id=(masked==AMOTION_EVENT_ACTION_CANCEL)?-1:AMotionEvent_getPointerId(event,index);
        if(id==-1||id==e->flightPointer){e->flightPointer=-1;e->stickX=e->stickY=0;}
        if(id==-1||id==e->afterburnerPointer){e->afterburnerPointer=-1;e->afterburner=false;}
        return 1;
    }
    return 1;
}
static void onAppCmd(android_app* app,int32_t cmd){
    auto* e=static_cast<Engine*>(app->userData);if(!e)return;
    switch(cmd){
        case APP_CMD_INIT_WINDOW:
            if(app->window&&!e->initialized){
                LOGE("APP_CMD_INIT_WINDOW received");
                initDisplay(*e);
            }
            break;
        case APP_CMD_TERM_WINDOW:shutdownDisplay(*e);break;
        case APP_CMD_GAINED_FOCUS:break;
        default:break;
    }
}
void android_main(android_app* app){
    Engine engine{};engine.app=app;app->userData=&engine;app->onAppCmd=onAppCmd;app->onInputEvent=onInput;
    int64_t previous=0;
    while(true){
        int events=0;
        android_poll_source* source=nullptr;
        int ident;
        do {
            // Once the EGL window exists, never block waiting for another input event:
            // the renderer must continue producing frames even when the player is idle.
            ident=ALooper_pollOnce(engine.initialized?0:-1,nullptr,&events,reinterpret_cast<void**>(&source));
            if(ident>=0&&source)source->process(app,source);
            if(app->destroyRequested){shutdownDisplay(engine);return;}
        } while(ident>=0);

        if(engine.initialized){
            timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
            int64_t current=(int64_t)now.tv_sec*1000000000LL+now.tv_nsec;
            float dt=previous?((current-previous)/1000000000.0f):(1.0f/60.0f);
            previous=current;
            render(engine,dt);
        }
    }
}
