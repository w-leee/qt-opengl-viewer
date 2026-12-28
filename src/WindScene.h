#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QMatrix4x4>
#include <QPoint>
#include <vector>

class WindScene : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
public:
    explicit WindScene(QWidget *parent = nullptr);
    ~WindScene() override;
    void setSelected(int index, const QString &id);
    void setTurbineCount(int count);
    void advance(float seconds);
    void resetCamera();
protected:
    void initializeGL() override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
private:
    void addTriangle(const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &color);
    void cylinder(float radiusBottom, float radiusTop, float height, const QVector3D &color, int segments = 16);
    void box(float x, float y, float z, const QVector3D &color);
    void renderMesh(const QMatrix4x4 &model, const QMatrix4x4 &vp);
    void drawTurbine(const QVector3D &position, const QMatrix4x4 &vp, bool selected, int index);
    QOpenGLShaderProgram program;
    QOpenGLBuffer vbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLVertexArrayObject vao;
    std::vector<float> vertices;
    QPoint lastMouse;
    float yaw = 35.0f, pitch = 24.0f, distance = 18.0f, angle = 0.0f;
    int selected = 0;
    int turbineCount = 0;
    QString selectedId;
    bool ready = false;
};
