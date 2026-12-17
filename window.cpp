#include "window.h"

#include <QKeyEvent>
#include <QFile>
#include <QLabel>
#include <QMouseEvent>
#include <QCheckBox>
#include <QSlider>
#include <QVector2D>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <limits>
#include <random>

namespace {

int movementKey(const QKeyEvent* event)
{
    switch (event->nativeVirtualKey()) {
    case 0x57: return Qt::Key_W;
    case 0x41: return Qt::Key_A;
    case 0x53: return Qt::Key_S;
    case 0x44: return Qt::Key_D;
    case 0x51: return Qt::Key_Q;
    case 0x45: return Qt::Key_E;
    default: return event->key();
    }
}

bool calculateSphereScale(const char* modelPath, QVector3D& sphereScale, float& sphereInflation)
{
    QFile file(modelPath);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const QByteArray bytes = file.readAll();
    tinygltf::TinyGLTF parser;
    tinygltf::Model model;
    std::string error;
    std::string warning;
    if (!parser.LoadBinaryFromMemory(&model, &error, &warning, reinterpret_cast<const unsigned char*>(bytes.constData()),
                                    static_cast<unsigned int>(bytes.size())))
        return false;

    const float maxFloat = std::numeric_limits<float>::max();
    QVector3D minimum(maxFloat, maxFloat, maxFloat);
    QVector3D maximum(-maxFloat, -maxFloat, -maxFloat);

    std::function<void(int, QMatrix4x4)> visitNode =
        [&](int nodeIndex, QMatrix4x4 transform) {
            const tinygltf::Node& node = model.nodes[nodeIndex];
            if (node.matrix.size() == 16) {
                std::array<float, 16> matrixData;
                std::transform(node.matrix.begin(), node.matrix.end(), matrixData.begin(),
                               [](double value) { return static_cast<float>(value); });
                transform *= QMatrix4x4(matrixData.data()).transposed();
            }

            if (node.mesh != -1) {
                const tinygltf::Mesh& mesh = model.meshes[node.mesh];
                for (const tinygltf::Primitive& primitive : mesh.primitives) {
                    const auto position = primitive.attributes.find("POSITION");
                    if (position == primitive.attributes.end())
                        continue;

                    const tinygltf::Accessor& accessor = model.accessors[position->second];
                    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
                    const tinygltf::Buffer& buffer = model.buffers[view.buffer];
                    const unsigned char* data =
                        buffer.data.data() + view.byteOffset + accessor.byteOffset;

                    for (size_t i = 0; i < accessor.count; ++i) {
                        float coordinates[3];
                        std::memcpy(coordinates, data + i * sizeof(coordinates), sizeof(coordinates));
                        const QVector3D point = transform * QVector3D(coordinates[0], coordinates[1], coordinates[2]);
                        minimum.setX(std::min(minimum.x(), point.x()));
                        minimum.setY(std::min(minimum.y(), point.y()));
                        minimum.setZ(std::min(minimum.z(), point.z()));
                        maximum.setX(std::max(maximum.x(), point.x()));
                        maximum.setY(std::max(maximum.y(), point.y()));
                        maximum.setZ(std::max(maximum.z(), point.z()));
                    }
                }
            }

            for (int child : node.children)
                visitNode(child, transform);
        };

    QMatrix4x4 identity;
    identity.setToIdentity();
    for (int rootNode : model.scenes[0].nodes)
        visitNode(rootNode, identity);

    const QVector3D extent = maximum - minimum;
    const float largestExtent = std::max({extent.x(), extent.y(), extent.z()});
    sphereScale.setX(extent.x() > 0.0f ? largestExtent / extent.x() : 1.0f);
    sphereScale.setY(extent.y() > 0.0f ? largestExtent / extent.y() : 1.0f);
    sphereScale.setZ(extent.z() > 0.0f ? largestExtent / extent.z() : 1.0f);
    const float smallestExtent = std::min({extent.x(), extent.y(), extent.z()});
    const float aspect = largestExtent > 0.0f ? smallestExtent / largestExtent : 1.0f;
    sphereInflation = aspect < 0.25f ? 0.75f * (1.0f - aspect / 0.25f) : 0.0f;
    return true;
}

}

Window::Window()
{
    setFocusPolicy(Qt::StrongFocus);

    // Add label for FPS
    auto* fpsLabel = new QLabel("FPS: 0", this);
    fpsLabel->setStyleSheet("QLabel { color: white; }");
    fpsLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    fpsLabel->adjustSize();
    fpsLabel->move(0, 0);
    fpsLabel->raise();

    auto makeSlider = [this](int x, int y, int w, int minV, int maxV, int initV,
                            const QString& name, auto onChanged) {
        auto* lbl = new QLabel(QString("%1: %2").arg(name).arg(initV), this);
        lbl->setStyleSheet("QLabel { color: white; background: rgba(0,0,0,128); }");
        lbl->move(x, y);
        lbl->adjustSize();

        auto* s = new QSlider(Qt::Horizontal, this);
        s->setRange(minV, maxV);
        s->setValue(initV);
        s->setGeometry(x, y + 20, w, 20);
        s->setStyleSheet("QSlider { background: rgba(0,0,0,64); }");

        connect(s, &QSlider::valueChanged, this,
                [lbl, name, onChanged](int v) {
                    lbl->setText(QString("%1: %2").arg(name).arg(v));
                    lbl->adjustSize();
                    onChanged(v);
                });
        return s;
    };

    auto* morphSlider = makeSlider(12, 30, 280, 0, 200, 0, "Морфинг",
                                  [this](int value) {
                                      morph_ = value / 100.0f;
                                      update();
                                  });
    morphSlider->setFocusPolicy(Qt::NoFocus);

    auto* directionalSlider = makeSlider(12, 80, 210, 0, 100, 80, "Направленный свет",
                                        [this](int value) {
                                            directionalIntensity_ = value / 100.0f;
                                            update();
                                        });
    directionalSlider->setFocusPolicy(Qt::NoFocus);

    auto* spotSlider = makeSlider(12, 130, 210, 0, 100, 80, "Прожектор",
                                 [this](int value) {
                                     spotIntensity_ = value / 100.0f;
                                     update();
                                 });
    spotSlider->setFocusPolicy(Qt::NoFocus);

    auto* cutoffSlider = makeSlider(12, 180, 210, 5, 60, 15, "Угол прожектора",
                                   [this](int value) {
                                       spotCutoff_ = static_cast<float>(value);
                                       update();
                                   });
    cutoffSlider->setFocusPolicy(Qt::NoFocus);

    auto* sampleSlider = makeSlider(12, 230, 210, 4, 64, ssaoSampleCount_, "SSAO выборки",
                                   [this](int value) {
                                       ssaoSampleCount_ = value;
                                       update();
                                   });
    sampleSlider->setFocusPolicy(Qt::NoFocus);

    auto* radiusSlider = makeSlider(12, 280, 210, 5, 150, 50, "SSAO радиус (x0.01)",
                                   [this](int value) {
                                       ssaoRadius_ = value / 100.0f;
                                       update();
                                   });
    radiusSlider->setFocusPolicy(Qt::NoFocus);

    auto* biasSlider = makeSlider(12, 330, 210, 0, 100, 5, "SSAO bias (x0.001)",
                                 [this](int value) {
                                     ssaoBias_ = value / 1000.0f;
                                     update();
                                 });
    biasSlider->setFocusPolicy(Qt::NoFocus);

    auto* filterSlider = makeSlider(12, 380, 210, 0, 4, filterRadius_, "Фильтр радиус (px)",
                                   [this](int value) {
                                       filterRadius_ = value;
                                       update();
                                   });
    filterSlider->setFocusPolicy(Qt::NoFocus);

    auto* sharpnessSlider = makeSlider(12, 430, 210, 1, 100, 40, "Фильтр резкость",
                                      [this](int value) {
                                          filterSharpness_ = value / 10.0f;
                                          update();
                                      });
    sharpnessSlider->setFocusPolicy(Qt::NoFocus);

    auto* ssaoDebug = new QCheckBox("Показать буфер SSAO", this);
    ssaoDebug->setStyleSheet("QCheckBox { color: white; background: rgba(0,0,0,128); }");
    ssaoDebug->move(12, 485);
    ssaoDebug->setChecked(showSsao_);
    connect(ssaoDebug, &QCheckBox::toggled, this, [this](bool checked) {
        showSsao_ = checked;
        update();
    });

    auto* lightingToggle = new QCheckBox("Освещение", this);
    lightingToggle->setStyleSheet("QCheckBox { color: white; background: rgba(0,0,0,128); }");
    lightingToggle->move(12, 510);
    lightingToggle->setChecked(lightingEnabled_);
    connect(lightingToggle, &QCheckBox::toggled, this, [this](bool checked) {
        lightingEnabled_ = checked;
        update();
    });

    connect(this, &Window::fpsUpdated, [fpsLabel](double fps) {
        fpsLabel->setText(QString("FPS: %1").arg(fps, 0, 'f', 0));
        fpsLabel->adjustSize();
    });

    cameraTimer_.setInterval(16);
    connect(&cameraTimer_, &QTimer::timeout, this, [this]() {
        const float deltaTime = timer_.restart() / 1000.0f;
        const QVector3D front(qCos(qDegreesToRadians(yaw_)) * qCos(qDegreesToRadians(pitch_)),
                              qSin(qDegreesToRadians(pitch_)),
                              qSin(qDegreesToRadians(yaw_)) * qCos(qDegreesToRadians(pitch_)));
        const QVector3D right = QVector3D::crossProduct(front, QVector3D(0.0f, 1.0f, 0.0f)).normalized();
        QVector3D movement;

        if (pressedKeys_.contains(Qt::Key_W)) movement += front;
        if (pressedKeys_.contains(Qt::Key_S)) movement -= front;
        if (pressedKeys_.contains(Qt::Key_D)) movement += right;
        if (pressedKeys_.contains(Qt::Key_A)) movement -= right;
        if (pressedKeys_.contains(Qt::Key_E)) movement += QVector3D(0.0f, 1.0f, 0.0f);
        if (pressedKeys_.contains(Qt::Key_Q)) movement -= QVector3D(0.0f, 1.0f, 0.0f);

        if (!movement.isNull())
            cameraPosition_ += movement.normalized() * (1.5f * deltaTime);
        update();
    });
}

Window::~Window()
{
    if (context()) {
        makeCurrent();
        glDeleteTextures(1, &sceneColorTexture_);
        glDeleteTextures(1, &depthTexture_);
        glDeleteTextures(1, &ssaoTexture_);
        glDeleteFramebuffers(1, &sceneFramebuffer_);
        glDeleteFramebuffers(1, &ssaoFramebuffer_);
        screenVbo_.destroy();
        screenVao_.destroy();
        doneCurrent();
    }
    program_.reset();
}

void Window::onInit()
{
    // Configure shaders
    program_ = std::make_unique<QOpenGLShaderProgram>(this);
    program_->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/template.vs");
    program_->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/template.fs");
    if (!program_->link()) {
        qDebug() << "Ошибка линковки:" << program_->log();
    }
    program_->bind();

    // models/christmas_village.glb
    // models/coliseum.glb
    // models/portal_gun.glb

    const char* modelPath = ":/models/danny_trejo.glb";
    const char* secondModelPath = ":/models/machete.glb";
    const char* roomPath = ":/models/room.glb";

    gltfmodel_ = std::make_unique<GltfModel>();
    GltfLoader loader = GltfLoader();
    int result = loader.loadModel(*gltfmodel_, modelPath);
    if (result != 0) {
        qDebug() << "Ошибка загрузки модели";
    }

    calculateSphereScale(modelPath, sphereScale_, sphereInflation_);
    gltfmodel_->translateToCoordinates(0.0, 0.0, 0.0);
    gltfmodel_->fitToBoundingBox(0.5, 0.5, 0.5);
    gltfmodel_->onInit(*program_);

    secondGltfModel_ = std::make_unique<GltfModel>();
    GltfLoader secondLoader;
    result = secondLoader.loadModel(*secondGltfModel_, secondModelPath);
    if (result != 0) {
        qDebug() << "Ошибка загрузки второй модели";
    }

    calculateSphereScale(secondModelPath, secondSphereScale_, secondSphereInflation_);
    secondGltfModel_->translateToCoordinates(0.0, 0.0, 0.0);
    secondGltfModel_->fitToBoundingBox(0.5, 0.5, 0.5);
    secondGltfModel_->onInit(*program_);

    roomModel_ = std::make_unique<GltfModel>();
    GltfLoader roomLoader;
    result = roomLoader.loadModel(*roomModel_, roomPath);
    if (result != 0) {
        qDebug() << "Ошибка загрузки комнаты";
    }
    roomModel_->translateToCoordinates(0.0, 0.0, 5.0);
    roomModel_->fitToBoundingBox(10.0, 10.0, 10.0);
    roomModel_->onInit(*program_);

    // Configure uniforms
    modelUniform_ = program_->uniformLocation("model");
    viewUniform_ = program_->uniformLocation("view");
    projectionUniform_ = program_->uniformLocation("projection");

    viewPosUniform_ = program_->uniformLocation("view_pos");
    morphUniform_ = program_->uniformLocation("morph");
    sphereScaleUniform_ = program_->uniformLocation("sphere_scale");
    sphereInflationUniform_ = program_->uniformLocation("sphere_inflation");
    directionalIntensityUniform_ = program_->uniformLocation("directional_intensity");
    spotIntensityUniform_ = program_->uniformLocation("spot_intensity");
    spotCutoffUniform_ = program_->uniformLocation("spot_cutoff");

    ssaoProgram_ = std::make_unique<QOpenGLShaderProgram>(this);
    ssaoProgram_->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/screen.vs");
    ssaoProgram_->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/ssao.fs");
    ssaoProgram_->link();
    ssaoProgram_->bind();
    ssaoProgram_->setUniformValue("depth_map", 0);

    std::default_random_engine randomEngine;
    std::uniform_real_distribution<float> random01(0.0f, 1.0f);
    std::uniform_real_distribution<float> randomXY(-1.0f, 1.0f);
    for (size_t i = 0; i < ssaoKernel_.size(); ++i) {
        QVector3D sample(randomXY(randomEngine), randomXY(randomEngine), random01(randomEngine));
        sample.normalize();
        sample *= random01(randomEngine);
        const float fraction = static_cast<float>(i) / ssaoKernel_.size();
        sample *= 0.1f + 0.9f * fraction * fraction;
        ssaoKernel_[i] = sample;
    }
    ssaoProgram_->setUniformValueArray("samples", ssaoKernel_.data(),
                                       static_cast<int>(ssaoKernel_.size()));
    ssaoProgram_->release();

    compositeProgram_ = std::make_unique<QOpenGLShaderProgram>(this);
    compositeProgram_->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/screen.vs");
    compositeProgram_->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/composite.fs");
    compositeProgram_->link();
    compositeProgram_->bind();
    compositeProgram_->setUniformValue("scene_color", 0);
    compositeProgram_->setUniformValue("ao_texture", 1);
    compositeProgram_->setUniformValue("depth_map", 2);
    compositeProgram_->release();

    const GLfloat screenVertices[] = {
        -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f
    };
    screenVao_.create();
    screenVbo_.create();
    screenVao_.bind();
    screenVbo_.bind();
    screenVbo_.allocate(screenVertices, static_cast<int>(sizeof(screenVertices)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), nullptr);
    screenVbo_.release();
    screenVao_.release();

    timer_.start();
    cameraTimer_.start();

    // Еnable depth test and face culling
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    // Clear all FBO buffers
    glClearColor(0.04f, 0.04f, 0.05f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Window::onRender()
{
    const QVector3D front(qCos(qDegreesToRadians(yaw_)) * qCos(qDegreesToRadians(pitch_)),
                          qSin(qDegreesToRadians(pitch_)),
                          qSin(qDegreesToRadians(yaw_)) * qCos(qDegreesToRadians(pitch_)));
    view_.setToIdentity();
    view_.lookAt(cameraPosition_, cameraPosition_ + front, QVector3D(0.0f, 1.0f, 0.0f));

    glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer_);
    glViewport(0, 0, width(), height());
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClear(GL_DEPTH_BUFFER_BIT);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawScene();

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glClear(GL_COLOR_BUFFER_BIT);
    drawScene();
    glDepthFunc(GL_LESS);

    glBindFramebuffer(GL_FRAMEBUFFER, ssaoFramebuffer_);
    glViewport(0, 0, width(), height());
    glDisable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    ssaoProgram_->bind();
    ssaoProgram_->setUniformValue("inverse_projection", projection_.inverted());
    ssaoProgram_->setUniformValue("projection", projection_);
    ssaoProgram_->setUniformValue("sample_count", ssaoSampleCount_);
    ssaoProgram_->setUniformValue("radius", ssaoRadius_);
    ssaoProgram_->setUniformValue("bias", ssaoBias_);
    screenVao_.bind();
    glDrawArrays(GL_TRIANGLES, 0, 6);
    ssaoProgram_->release();

    glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
    glViewport(0, 0, width(), height());
    glClear(GL_COLOR_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneColorTexture_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, ssaoTexture_);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    compositeProgram_->bind();
    compositeProgram_->setUniformValue("filter_radius", filterRadius_);
    compositeProgram_->setUniformValue("filter_sharpness", filterSharpness_);
    compositeProgram_->setUniformValue("show_ao", showSsao_ ? 1 : 0);
    compositeProgram_->setUniformValue("inverse_projection", projection_.inverted());
    compositeProgram_->setUniformValue("texel_size", QVector2D(1.0f / width(), 1.0f / height()));
    screenVao_.bind();
    glDrawArrays(GL_TRIANGLES, 0, 6);
    compositeProgram_->release();
    screenVao_.release();
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_DEPTH_TEST);
}

void Window::drawScene()
{
    model_.setToIdentity();
    program_->bind();

    // Update uniform values
    program_->setUniformValue(modelUniform_, model_);
    program_->setUniformValue(viewUniform_, view_);
    program_->setUniformValue(projectionUniform_, projection_);
    program_->setUniformValue(viewPosUniform_, cameraPosition_);
    program_->setUniformValue(directionalIntensityUniform_, lightingEnabled_ ? directionalIntensity_ : 0.0f);
    program_->setUniformValue(spotIntensityUniform_, lightingEnabled_ ? spotIntensity_ : 0.0f);
    program_->setUniformValue("lighting_enabled", lightingEnabled_ ? 1 : 0);
    program_->setUniformValue(spotCutoffUniform_, static_cast<float>(qCos(qDegreesToRadians(spotCutoff_))));

    program_->setUniformValue(morphUniform_, 0.0f);
    program_->setUniformValue(sphereScaleUniform_, QVector3D(1.0f, 1.0f, 1.0f));
    program_->setUniformValue(sphereInflationUniform_, 0.0f);
    program_->release();
    glDisable(GL_CULL_FACE);
    roomModel_->onRender(*program_);
    glEnable(GL_CULL_FACE);

    program_->bind();
    if (morph_ <= 1.0f) {
        program_->setUniformValue(morphUniform_, morph_);
        program_->setUniformValue(sphereScaleUniform_, sphereScale_);
        program_->setUniformValue(sphereInflationUniform_, sphereInflation_);
    } else {
        program_->setUniformValue(morphUniform_, 2.0f - morph_);
        program_->setUniformValue(sphereScaleUniform_, secondSphereScale_);
        program_->setUniformValue(sphereInflationUniform_, secondSphereInflation_);
    }
    program_->release();

    if (morph_ <= 1.0f)
        gltfmodel_->onRender(*program_);
    else
        secondGltfModel_->onRender(*program_);
}

void Window::onResize(const size_t width, const size_t height)
{
    // Configure viewport
    glViewport(0, 0, static_cast<GLint>(width), static_cast<GLint>(height));

    // Configure matrix
    const auto aspect = static_cast<float>(width) / static_cast<float>(height);
    const auto zNear = 0.1f;
    const auto zFar = 100.0f;
    const auto fov = 60.0f;
    projection_.setToIdentity();
    projection_.perspective(fov, aspect, zNear, zFar);
    createRenderTargets(static_cast<int>(width), static_cast<int>(height));
}

void Window::createRenderTargets(const int width, const int height)
{
    glDeleteTextures(1, &sceneColorTexture_);
    glDeleteTextures(1, &depthTexture_);
    glDeleteTextures(1, &ssaoTexture_);
    glDeleteFramebuffers(1, &sceneFramebuffer_);
    glDeleteFramebuffers(1, &ssaoFramebuffer_);

    glGenFramebuffers(1, &sceneFramebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer_);

    glGenTextures(1, &sceneColorTexture_);
    glBindTexture(GL_TEXTURE_2D, sceneColorTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColorTexture_, 0);

    glGenTextures(1, &depthTexture_);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture_, 0);

    glGenFramebuffers(1, &ssaoFramebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, ssaoFramebuffer_);
    glGenTextures(1, &ssaoTexture_);
    glBindTexture(GL_TEXTURE_2D, ssaoTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, width, height, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoTexture_, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
}

void Window::keyPressEvent(QKeyEvent* event)
{
    const int key = movementKey(event);
    if (key == Qt::Key_W || key == Qt::Key_A || key == Qt::Key_S ||
        key == Qt::Key_D || key == Qt::Key_Q || key == Qt::Key_E) {
        if (!event->isAutoRepeat())
            pressedKeys_.insert(key);
        event->accept();
    } else {
        OpenGLWidget::keyPressEvent(event);
    }
}

void Window::keyReleaseEvent(QKeyEvent* event)
{
    const int key = movementKey(event);
    if (key == Qt::Key_W || key == Qt::Key_A || key == Qt::Key_S ||
        key == Qt::Key_D || key == Qt::Key_Q || key == Qt::Key_E) {
        if (!event->isAutoRepeat())
            pressedKeys_.remove(key);
        event->accept();
    } else {
        OpenGLWidget::keyReleaseEvent(event);
    }
}

void Window::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        rotatingCamera_ = true;
        lastMousePosition_ = event->pos();
        setFocus();
        event->accept();
    } else {
        OpenGLWidget::mousePressEvent(event);
    }
}

void Window::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        rotatingCamera_ = false;
        event->accept();
    } else {
        OpenGLWidget::mouseReleaseEvent(event);
    }
}

void Window::mouseMoveEvent(QMouseEvent* event)
{
    if (!rotatingCamera_) {
        OpenGLWidget::mouseMoveEvent(event);
        return;
    }
    const QPoint position = event->pos();
    const QPoint delta = position - lastMousePosition_;
    lastMousePosition_ = position;
    yaw_ += delta.x() * 0.2f;
    pitch_ = qBound(-89.0f, pitch_ - delta.y() * 0.2f, 89.0f);
    update();
    event->accept();
}
