#pragma once

#include "gltfloader/gltfloader.h"
#include "openglwidget.h"

#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QPoint>
#include <QSet>
#include <QTimer>
#include <QVector3D>
#include <QWindow>

#include <array>

class QKeyEvent;
class QMouseEvent;

class Window : public OpenGLWidget
{
    Q_OBJECT

public:
    Window();
    ~Window();

    void onInit() override;
    void onRender() override;
    void onResize(size_t width, size_t height) override;

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    void drawScene();
    void createRenderTargets(int width, int height);

    GLint viewPosUniform_ = -1;
    GLint modelUniform_ = -1;
    GLint viewUniform_ = -1;
    GLint projectionUniform_ = -1;
    GLint morphUniform_ = -1;
    GLint sphereScaleUniform_ = -1;
    GLint sphereInflationUniform_ = -1;
    GLint directionalIntensityUniform_ = -1;
    GLint spotIntensityUniform_ = -1;
    GLint spotCutoffUniform_ = -1;

    std::unique_ptr<QOpenGLShaderProgram> ssaoProgram_;
    std::unique_ptr<QOpenGLShaderProgram> compositeProgram_;
    GLuint sceneFramebuffer_ = 0;
    GLuint sceneColorTexture_ = 0;
    GLuint depthTexture_ = 0;
    GLuint ssaoFramebuffer_ = 0;
    GLuint ssaoTexture_ = 0;
    QOpenGLVertexArrayObject screenVao_;
    QOpenGLBuffer screenVbo_{QOpenGLBuffer::Type::VertexBuffer};
    std::array<QVector3D, 64> ssaoKernel_;

    QElapsedTimer timer_;
    QTimer cameraTimer_;
    QSet<int> pressedKeys_;

    QMatrix4x4 model_;
    QMatrix4x4 view_;
    QMatrix4x4 projection_;
    QVector3D cameraPosition_{0.0f, 0.0f, 1.0f};
    QVector3D sphereScale_{0.5f, 0.5f, 0.5f};
    float sphereInflation_ = 0.0f;
    QVector3D secondSphereScale_{0.5f, 0.5f, 0.5f};
    float secondSphereInflation_ = 0.0f;
    QPoint lastMousePosition_;
    float yaw_ = -90.0f;
    float pitch_ = 0.0f;
    float morph_ = 0.0f;
    float directionalIntensity_ = 0.8f;
    float spotIntensity_ = 0.8f;
    float spotCutoff_ = 15.0f;
    int ssaoSampleCount_ = 32;
    float ssaoRadius_ = 0.5f;
    float ssaoBias_ = 0.005f;
    int filterRadius_ = 2;
    float filterSharpness_ = 4.0f;
    bool showSsao_ = false;
    bool lightingEnabled_ = true;
    bool rotatingCamera_ = false;

    std::unique_ptr<GltfModel> gltfmodel_;
    std::unique_ptr<GltfModel> secondGltfModel_;
    std::unique_ptr<GltfModel> roomModel_;

    QOpenGLBuffer vbo_{QOpenGLBuffer::Type::VertexBuffer};
    QOpenGLBuffer ibo_{QOpenGLBuffer::Type::IndexBuffer};
    QOpenGLVertexArrayObject vao_;

    std::unique_ptr<QOpenGLShaderProgram> program_;

    bool animated_ = true;
};
