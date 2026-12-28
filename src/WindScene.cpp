#include "WindScene.h"
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QDebug>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {
const QVector3D positions[] = {{-4.2f,0,0}, {0,0,-1.0f}, {4.2f,0,0}};
const QVector3D white(0.72f,0.86f,0.90f), dark(0.12f,0.25f,0.29f), cyan(0.04f,0.82f,0.77f);
}
WindScene::WindScene(QWidget *parent) : QOpenGLWidget(parent) { setMinimumSize(450, 380); setMouseTracking(true); }
WindScene::~WindScene() {
    if (context() && context()->isValid()) { makeCurrent(); vao.destroy(); vbo.destroy(); program.removeAllShaders(); doneCurrent(); }
}
void WindScene::setSelected(int index, const QString &id) { selected = index; selectedId = id; update(); }
void WindScene::setTurbineCount(int count) { turbineCount = std::clamp(count, 0, 3); update(); }
void WindScene::advance(float seconds) { angle = std::fmod(angle + seconds * 28.0f, 360.0f); update(); }
void WindScene::resetCamera() { yaw=35; pitch=24; distance=18; update(); }
void WindScene::initializeGL() {
    if (!initializeOpenGLFunctions()) { qCritical() << "OpenGL 3.3 unavailable"; return; }
    const char *vs = R"(#version 330 core
layout(location=0) in vec3 pos; layout(location=1) in vec3 col; layout(location=2) in vec3 normal;
uniform mat4 mvp; uniform mat4 model; out vec3 vColor; out vec3 vNormal;
void main(){gl_Position=mvp*vec4(pos,1.0); vColor=col; vNormal=mat3(transpose(inverse(model)))*normal;})";
    const char *fs = R"(#version 330 core
in vec3 vColor; in vec3 vNormal; out vec4 frag;
void main(){float light=0.50+0.50*max(dot(normalize(vNormal),normalize(vec3(-0.4,0.9,0.6))),0.0); frag=vec4(vColor*light,1.0);})";
    if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex,vs) || !program.addShaderFromSourceCode(QOpenGLShader::Fragment,fs) || !program.link()) { qCritical() << program.log(); return; }
    if (!vao.create() || !vbo.create()) { qCritical() << "Failed to create buffers"; return; }
    vao.bind(); vbo.bind(); vbo.setUsagePattern(QOpenGLBuffer::DynamicDraw);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,9*sizeof(float),nullptr); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,9*sizeof(float),reinterpret_cast<void*>(3*sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,9*sizeof(float),reinterpret_cast<void*>(6*sizeof(float))); glEnableVertexAttribArray(2);
    vao.release(); vbo.release(); ready=true;
}
void WindScene::addTriangle(const QVector3D &a,const QVector3D &b,const QVector3D &c,const QVector3D &color) {
    QVector3D n=QVector3D::crossProduct(b-a,c-a).normalized();
    for (auto p : {a,b,c}) { vertices.insert(vertices.end(), {p.x(),p.y(),p.z(),color.x(),color.y(),color.z(),n.x(),n.y(),n.z()}); }
}
void WindScene::cylinder(float r0,float r1,float h,const QVector3D &color,int segments) {
    for(int i=0;i<segments;++i) {
        float a=2.0f*float(M_PI)*i/segments, b=2.0f*float(M_PI)*(i+1)/segments;
        QVector3D p(r0*std::cos(a),0,r0*std::sin(a)), q(r0*std::cos(b),0,r0*std::sin(b));
        QVector3D r(r1*std::cos(a),h,r1*std::sin(a)), s(r1*std::cos(b),h,r1*std::sin(b));
        addTriangle(p,r,q,color); addTriangle(q,r,s,color); addTriangle({0,h,0},s,r,color);
    }
}
void WindScene::box(float x,float y,float z,const QVector3D &c) {
    QVector3D p[8]={{-x/2,0,-z/2},{x/2,0,-z/2},{x/2,y,-z/2},{-x/2,y,-z/2},{-x/2,0,z/2},{x/2,0,z/2},{x/2,y,z/2},{-x/2,y,z/2}};
    int faces[][4]={{4,5,6,7},{1,0,3,2},{0,4,7,3},{5,1,2,6},{3,7,6,2},{0,1,5,4}};
    for(auto &f:faces){addTriangle(p[f[0]],p[f[1]],p[f[2]],c);addTriangle(p[f[0]],p[f[2]],p[f[3]],c);}
}
void WindScene::renderMesh(const QMatrix4x4 &model,const QMatrix4x4 &vp) {
    if(vertices.empty()) return;
    program.setUniformValue("model",model); program.setUniformValue("mvp",vp*model);
    vbo.allocate(vertices.data(),int(vertices.size()*sizeof(float))); glDrawArrays(GL_TRIANGLES,0,int(vertices.size()/9)); vertices.clear();
}
void WindScene::drawTurbine(const QVector3D &pos,const QMatrix4x4 &vp,bool active,int index) {
    QMatrix4x4 m; m.translate(pos);
    cylinder(0.8f,0.8f,0.12f, active ? cyan : dark, 32); renderMesh(m,vp);
    cylinder(0.31f,0.16f,4.2f,white); renderMesh(m,vp);
    QMatrix4x4 nacelle=m; nacelle.translate(0,4.05f,0); box(.58f,.38f,1.05f,white); renderMesh(nacelle,vp);
    QMatrix4x4 hub=m; hub.translate(0,4.25f,0.62f); hub.rotate(90,1,0,0); cylinder(.25f,.20f,.28f,cyan); renderMesh(hub,vp);
    for(int blade=0;blade<3;++blade) {
        QMatrix4x4 rotor=m; rotor.translate(0,4.25f,0.75f); rotor.rotate(angle+index*17+blade*120,0,0,1);
        QVector3D a(-.13f,.15f,0), b(.13f,.15f,0), c(.09f,2.0f,0), d(-.04f,2.35f,0);
        addTriangle(a,b,c,white); addTriangle(a,c,d,white); addTriangle(c,b,a,white); addTriangle(d,c,a,white); renderMesh(rotor,vp);
    }
}
void WindScene::paintGL() {
    if(!ready) return;
    glEnable(GL_DEPTH_TEST); glClearColor(.025f,.055f,.075f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    QMatrix4x4 projection; projection.perspective(42.0f,float(width())/float(std::max(1,height())),.1f,100.f);
    float y=qDegreesToRadians(yaw), p=qDegreesToRadians(pitch);
    QVector3D eye(distance*std::sin(y)*std::cos(p), 3.0f+distance*std::sin(p), distance*std::cos(y)*std::cos(p));
    QMatrix4x4 view; view.lookAt(eye,{0,2.0f,0},{0,1,0}); QMatrix4x4 vp=projection*view;
    program.bind(); vao.bind(); vbo.bind();
    QMatrix4x4 world;
    box(24,.08f,16,{.055f,.13f,.15f}); renderMesh(world,vp);
    for(int i=-12;i<=12;++i) { QMatrix4x4 line; line.translate(float(i),.09f,0); box(.018f,.01f,16,{.06f,.24f,.25f}); renderMesh(line,vp); }
    for(int i=-8;i<=8;++i) { QMatrix4x4 line; line.translate(0,.09f,float(i)); box(24,.01f,.018f,{.06f,.24f,.25f}); renderMesh(line,vp); }
    for(int i=0;i<turbineCount;++i) drawTurbine(positions[i],vp,i==selected,i);
    vbo.release(); vao.release(); program.release();
    QPainter painter(this); painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor("#8ab5b7")); QFont font=painter.font(); font.setPointSize(9); painter.setFont(font);
    painter.drawText(QRect(20,18,width()-40,22),Qt::AlignLeft,"LIVE SCENE  /  WIND FARM 01");
    painter.drawText(QRect(20,height()-36,width()-40,22),Qt::AlignLeft,"拖动旋转视角    ·    滚轮缩放");
    painter.setPen(QColor("#51e5ca")); painter.drawText(QRect(20,18,width()-40,22),Qt::AlignRight,QString("FOCUS  /  %1").arg(selectedId.isEmpty() ? "--" : selectedId));
}
void WindScene::mousePressEvent(QMouseEvent *e) { lastMouse=e->pos(); }
void WindScene::mouseMoveEvent(QMouseEvent *e) { if(e->buttons() & Qt::LeftButton) { QPoint d=e->pos()-lastMouse; yaw+=d.x()*.4f; pitch=std::clamp(pitch+d.y()*.3f,5.f,75.f); update(); } lastMouse=e->pos(); }
void WindScene::wheelEvent(QWheelEvent *e) { distance=std::clamp(distance-e->angleDelta().y()/120.f,9.f,28.f); update(); e->accept(); }
