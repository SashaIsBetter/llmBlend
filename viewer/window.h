#pragma once
#include "scene.h"
#include <QVulkanFunctions>
#include <QVulkanWindow>
#include <QtWidgets>
struct View : QVulkanWindow {
  Scene scene;
  QVector<Shading> plume;
  int generation = 0;
  bool wire = false;
  QString selected;
  QPointF last, down;
  std::function<void(QString)> select;
  QVulkanWindowRenderer *createRenderer() override;
  Mat camera() {
    Mat p;
    p.perspective(scene.fov, float(width()) / std::max(1, height()),
                  (scene.eye - scene.target).length() * .001f,
                  (scene.eye - scene.target).length() * 1000.f);
    p.lookAt(scene.eye, scene.target, {0, 0, 1});
    return p;
  }
  void mousePressEvent(QMouseEvent *e) override { last = down = e->position(); }
  void mouseReleaseEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void wheelEvent(QWheelEvent *) override;
};
