#include "dynamics.h"
#include "window.h"
// Low-cost viewport representation. Offline tracing integrates the full grid.
static void showPlume(View &view) {
  auto &s = view.scene;
  view.plume.clear();
  auto g = s.gas;
  if (g.empty())
    return;
  auto data = dyn::gasData(g);
  auto dims = g["counts"].toArray();
  int nx = dims[0].toInt(), ny = dims[1].toInt();
  float h = num(g["cell"]);
  V origin = vec(g["min"]);
  Mesh m{};
  m.id = g["id"].toString();
  m.shader = Shader(J{{"color", "#ff8126"}});
  for (int i = 0; i < data.size() / 4;
       i += std::max(1, int(data.size() / 4 / 35000))) {
    float intensity = std::max(data[4 * i], data[4 * i + 1]);
    if (intensity < .08f)
      continue;
    float fire = std::clamp((data[4 * i + 1] - .6f) * .85f, 0.f, 1.f);
    V tint = V(.58f, .62f, .68f) * (1 - fire) +
             V(1, .23f + .48f * fire, .09f) * fire;
    view.plume.append(Shading{tint, .85f, 0.f, fire * fire * 3});
    V p = origin + V(i % nx + .5f, i / nx % ny + .5f, i / (nx * ny) + .5f) * h;
    float r = h * std::min(.8f, intensity * .45f);
    unsigned a = m.points.size();
    m.points << p + V(r, 0, -r) << p + V(-r, 0, -r) << p + V(0, r, r)
             << p + V(0, -r, r);
    m.indices << a << a + 1 << a + 2 << a << a + 3 << a + 1 << a + 2 << a + 1
              << a + 3 << a + 2 << a + 3 << a;
  }
  s.stats[m.id] =
      J{{"simulation_proxy", true}, {"triangles", int(m.indices.size() / 3)}};
  s.meshes.append(m);
}
void View::mouseMoveEvent(QMouseEvent *e) {
  auto delta = e->position() - last;
  last = e->position();
  if (!e->buttons())
    return;
  V d = scene.eye - scene.target, right = cross({0, 0, 1}, d).normalized(),
    up = cross(d, right).normalized();
  if (e->buttons() == Qt::LeftButton && !(e->modifiers() & Qt::ShiftModifier)) {
    auto next = QQuaternion::fromAxisAndAngle({0, 0, 1}, -delta.x() * .35) *
                QQuaternion::fromAxisAndAngle(right, -delta.y() * .35) * d;
    if (std::abs(next.normalized().z()) < .9998)
      scene.eye = scene.target + next;
  } else {
    V shift = (-right * delta.x() + up * delta.y()) * d.length() * .0015;
    scene.eye += shift;
    scene.target += shift;
  }
  requestUpdate();
}
void View::wheelEvent(QWheelEvent *e) {
  V d = scene.eye - scene.target;
  scene.eye =
      scene.target +
      d.normalized() *
          std::clamp(float(d.length() * std::exp(-e->angleDelta().y() * .001)),
                     1e-6f, 4000000.f);
  requestUpdate();
}
void View::mouseReleaseEvent(QMouseEvent *e) {
  if ((down - e->position()).manhattanLength() > 4)
    return;
  auto p = camera().inverted().map(
      V(2 * down.x() / width() - 1, 1 - 2 * down.y() / height(), 0));
  V ray = (p - scene.eye).normalized();
  float best = 1e20;
  QString id;
  for (auto &m : scene.meshes) {
    auto at = [&](int j) { return m.world.map(m.points[m.indices[j]]); };
    for (int j = 0; j < m.indices.size(); j += 3) {
      V a = at(j), u = at(j + 1) - a, v = at(j + 2) - a, q = cross(ray, v),
        s = scene.eye - a;
      float det = dot(q, u);
      if (std::abs(det) < 1e-9)
        continue;
      float x = dot(s, q) / det, y = dot(ray, cross(s, u)) / det,
            t = dot(v, cross(s, u)) / det;
      if (x >= 0 && y >= 0 && x + y <= 1 && t > 0 && t < best) {
        best = t;
        id = m.id;
      }
    }
  }
  select(id);
}
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  QDir::setCurrent(qEnvironmentVariable("LLMBLEND_HOME",QCoreApplication::applicationDirPath() + "/.."));
#ifndef __APPLE__
  QVulkanInstance instance;
  if (!instance.create()) {
    QMessageBox::critical(
        nullptr, "llmBlend",
        "Vulkan unavailable. Headless rendering remains available.");
    return 1;
  }
#endif
  QMainWindow win;
  win.setWindowTitle("llmBlend   /   Studio");
  win.resize(1250, 820);
  auto root = new QWidget;
  win.setCentralWidget(root);
  auto layout = new QVBoxLayout(root);
  layout->setContentsMargins(14, 10, 14, 10);
  layout->setSpacing(10);
  app.setStyle("Fusion");
  app.setStyleSheet(R"(
 QWidget {background:#101419;color:#d8e2eb;font:10pt 'Segoe UI';}
 QLabel#brand {color:#64ead1;font:bold 16pt 'Segoe UI';padding:0 22px 0 4px;}
 QLabel#title {font:600 11pt 'Segoe UI';color:white;}
 QLabel#muted {color:#8e9fb1;font:9pt 'Segoe UI';}
 QLabel#section {color:#83a4b4;font:bold 9pt 'Segoe UI';padding:8px 0 4px;}
 QPushButton,QComboBox,QLineEdit {padding:7px 11px;border:1px solid #313c48;border-radius:5px;background:#1c242d;}
 QPushButton:hover,QPushButton:checked {background:#2a4049;color:#84f5de;}
 QPushButton#primary {background:#63dfc3;color:#092a26;font-weight:bold;}
 QTreeWidget {background:#161d25;border:1px solid #26313b;border-radius:6px;outline:0;}
 QTreeWidget::item {height:27px;padding-left:4px;}
 QTreeWidget::item:selected {background:#254744;color:#8df7e2;}
 QSlider::groove:horizontal {background:#303a49;height:4px;}
 QSlider::sub-page:horizontal {background:#59d9c1;}
 QSlider::handle:horizontal {background:#92f5e1;width:10px;margin:-5px 0;border-radius:4px;}
 QScrollBar:vertical {width:10px;background:#171e26;} QScrollBar::handle:vertical {background:#3b4959;border-radius:4px;}
 )");
  auto label = [](QString s, QString name) {
    auto l = new QLabel(s);
    l->setObjectName(name);
    return l;
  };
  auto top = new QHBoxLayout;
  layout->addLayout(top);
  top->addWidget(label("llmBlend", "brand"));
  auto title = label("", "title");
  top->addWidget(title);
  top->addStretch();
  auto body = new QHBoxLayout;
  layout->addLayout(body, 1);
  auto v = new View;
#ifndef __APPLE__
  v->setVulkanInstance(&instance);
  auto devices = v->availablePhysicalDevices();
  int gpu = 0;
  for (int i = 0; i < devices.size(); i++)
    if (devices[i].deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
      gpu = i;
      break;
    }
  if (devices.isEmpty())
    return 2;
  v->setPhysicalDeviceIndex(gpu);
  if (v->supportedSampleCounts().contains(4))
    v->setSampleCount(4);
#endif
  auto viewport = QWidget::createWindowContainer(v);
  viewport->setMinimumSize(420, 320);
  body->addWidget(viewport, 1);
  auto side = new QVBoxLayout;
  body->addLayout(side);
  auto tree = new QTreeWidget;
  tree->setHeaderHidden(true);
  tree->setFixedWidth(254);
  tree->setIndentation(13);
  auto count = label("SCENE", "section");
  side->addWidget(count);
  auto search = new QLineEdit;
  search->setPlaceholderText("Filter objects");
  side->addWidget(search);
  side->addWidget(tree, 1);
  side->addWidget(label("INSPECTOR", "section"));
  auto info = label("Select an object", "title");
  side->addWidget(info);
  auto desc = label("", "muted");
  desc->setMinimumHeight(64);
  side->addWidget(desc);
  auto materials = new QComboBox;
  side->addWidget(materials);
  auto controls = new QHBoxLayout;
  side->addLayout(controls);
  auto timebar = new QHBoxLayout;
  layout->addLayout(timebar);
  auto frame = new QSlider(Qt::Horizontal);
  frame->setRange(0, 120);
  int fps = 24;
  auto rateLabel = label("24 FPS", "muted");
  auto current = label("000  /  120", "title");
  auto status = label("", "muted");
  auto foot = new QHBoxLayout;
  layout->addLayout(foot);
  foot->addWidget(status);
  foot->addStretch();
#ifdef __APPLE__
  foot->addWidget(label("Metal    /    Studio","muted"));
#else
  foot->addWidget(label(
      "Vulkan    /    " + QString::fromUtf8(devices[gpu].deviceName), "muted"));
#endif
  auto button = [&](QBoxLayout *box, QString text, auto fn) {
    auto b = new QPushButton(text);
    box->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, &win, fn);
    return b;
  };
  auto call = [&](QString op, J a = J{}) {
    auto p = new QProcess(&win);
#ifdef _WIN32
    p->setProgram(QCoreApplication::applicationDirPath() + "/llmblend.exe");
#else
    p->setProgram(QCoreApplication::applicationDirPath() + "/llmblend");
#endif
    p->setArguments({op, "-"});
    QObject::connect(p, &QProcess::finished, &win, [&, p, op](int code) {
      p->deleteLater();
      if (code) {
        QMessageBox::warning(&win, "llmBlend", p->readAllStandardError());
        return;
      }
      auto res = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
      if (res.contains("path")) {
        auto path = res["path"].toString();
        status->setText(path);
        if (op == "render.image") {
          auto preview = new QLabel(nullptr);
          preview->setAttribute(Qt::WA_DeleteOnClose);
          preview->setWindowTitle(path);
          preview->setPixmap(QPixmap(path));
          preview->show();
        }
      }
    });
    p->start();
    p->write(QJsonDocument(a).toJson(QJsonDocument::Compact));
    p->closeWriteChannel();
  };
  auto inspect = [&] {
    auto id = v->selected;
    auto o = v->scene.doc["objects"].toObject()[id].toObject();
    auto stats = v->scene.stats[id].toObject();
    info->setText(id.isEmpty() ? "Select an object" : id);
    bool field = stats["simulation_proxy"].toBool();
    materials->setEnabled(!id.isEmpty() && !field);
    if (field) {
      auto bake = v->scene.doc["dynamics"].toObject()["cache"].toObject();
      auto row = bake["frames"]
                     .toArray()
                     .at(frame->value() - bake["start"].toInt())
                     .toObject()["fields"]
                     .toObject()[id]
                     .toObject();
      if (row["gas"].toBool()) {
        desc->setText(
            QString("%1 cells   /   %2\nPeak heat   %3\nSmoke center   %4 m")
                .arg(row["count"].toInt())
                .arg(row["backend"].toString())
                .arg(row["peak_heat"].toDouble())
                .arg(row["smoke_z"].toDouble()));
      } else
        desc->setText(QString("Baked field   /   %1 particles\nMass   %2 "
                              "kg\nPeak speed   %3 m/s\n%4 triangles")
                          .arg(row["count"].toInt())
                          .arg(row["mass"].toDouble())
                          .arg(row["max_speed"].toDouble())
                          .arg(stats["triangles"].toInt()));
      v->requestUpdate();
      return;
    }
    materials->setCurrentText(o["material"].toString());
    auto mat = v->scene.doc["materials"]
                   .toObject()[o["material"].toString()]
                   .toObject();
    desc->setText(id.isEmpty()
                      ? "Click a surface or scene item"
                      : QString("%1   /   %2 triangles\n%3 vertices   /   %4 "
                                "modifiers\nMetallic  %5     Roughness  %6")
                            .arg(o["kind"].toString("Instance"))
                            .arg(stats["triangles"].toInt())
                            .arg(stats["vertices"].toInt())
                            .arg(o["modifiers"].toArray().size())
                            .arg(mat["metallic"].toDouble())
                            .arg(mat["roughness"].toDouble(.45)));
    if (!id.isEmpty()) {
      auto size =
          v->scene
              .measure("measure.object", {{"id", id}, {"unit", "mm"}})["size"]
              .toArray();
      desc->setText(desc->text() + QString("\nXYZ   %1 × %2 × %3 mm")
                                       .arg(size[0].toDouble(), 0, 'g', 9)
                                       .arg(size[1].toDouble(), 0, 'g', 9)
                                       .arg(size[2].toDouble(), 0, 'g', 9));
      desc->setToolTip(desc->text());
      desc->setWordWrap(true);
      desc->setMaximumWidth(254);
    }
    v->requestUpdate();
  };
  QObject::connect(tree, &QTreeWidget::currentItemChanged, &win,
                   [&](QTreeWidgetItem *i) {
                     v->selected = i ? i->text(0) : "";
                     inspect();
                   });
  v->select = [&](QString id) {
    auto items = tree->findItems(id, Qt::MatchExactly | Qt::MatchRecursive);
    tree->setCurrentItem(items.isEmpty() ? nullptr : items.first());
  };
  QObject::connect(search, &QLineEdit::textChanged, &win, [&](QString text) {
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
      (*it)->setHidden(!(*it)->childCount() &&
                       !(*it)->text(0).contains(text, Qt::CaseInsensitive));
  });
  QObject::connect(materials, &QComboBox::activated, &win, [&](int) {
    if (!v->selected.isEmpty())
      call("scene.modify",
           {{"id", v->selected}, {"material", materials->currentText()}});
  });
  QByteArray before;
  QDateTime modified;
  auto refresh = [&](bool reset) {
    QFile file("data/active.llmb");
    auto stamp = QFileInfo(file).lastModified();
    if (!reset && stamp == modified)
      return;
    if (!file.open(QIODevice::ReadOnly))
      return;
    modified = stamp;
    auto bytes = file.readAll();
    if (!reset && bytes == before)
      return;
    auto doc = QJsonDocument::fromJson(bytes).object();
    try {
      Scene next;
      next.build(doc, frame->value());
      if (!reset && v->scene.doc.value("camera") == doc.value("camera") &&
          v->scene.doc.value("name") == doc.value("name")) {
        next.eye = v->scene.eye;
        next.target = v->scene.target;
      }
      before = bytes;
      v->scene = std::move(next);
      showPlume(*v);
      auto bake = doc["dynamics"].toObject()["cache"].toObject();
      fps = std::clamp(bake["fps"].toInt(24), 1, 240);
      rateLabel->setText(QString::number(fps) + " FPS");
      frame->setRange(bake["start"].toInt(0), bake["end"].toInt(120));
      current->setText(QString("%1  /  %2")
                           .arg(frame->value(), 3, 10, QChar('0'))
                           .arg(frame->maximum()));
      v->generation++;
    } catch (std::exception &e) {
      status->setText(e.what());
      return;
    }
    auto id = v->selected;
    tree->clear();
    materials->clear();
    materials->addItem("");
    auto mats = doc["materials"].toObject();
    for (auto name : mats.keys()) {
      QPixmap swatch(16, 16);
      swatch.fill(QColor(mats[name].toObject()["color"].toString()));
      materials->addItem(QIcon(swatch), name);
    }
    QMap<QString, QTreeWidgetItem *> items;
    auto objects = doc["objects"].toObject();
    int triangles = 0;
    for (auto &m : v->scene.meshes) {
      auto i = new QTreeWidgetItem(QStringList{m.id});
      items[m.id] = i;
      if (m.indices.isEmpty())
        i->setForeground(0, QColor("#6f7e91"));
      triangles += m.indices.size() / 3;
    }
    for (auto it = items.begin(); it != items.end(); ++it) {
      auto parent = objects[it.key()].toObject()["parent"].toString();
      if (items.contains(parent))
        items[parent]->addChild(it.value());
      else
        tree->addTopLevelItem(it.value());
    }
    search->clear();
    v->select(id);
    inspect();
    count->setText(QString("SCENE    /    %1 OBJECTS").arg(items.size()));
    title->setText(doc["name"].toString());
    status->setText(QString("%1 triangles     •     Drag to orbit     /     "
                            "Shift + drag to pan     /     Scroll to zoom")
                        .arg(triangles));
  };
  button(top, "Open", [&] {
    auto list = QDir("data").entryList({"project-*.llmb"});
    for (auto &s : list)
      s = s.mid(8, s.size() - 13);
    auto name =
        QInputDialog::getItem(&win, "Open", "Saved projects", list, 0, false);
    if (!name.isEmpty())
      call("project.open", {{"name", name}});
  });
  button(top, "Save as", [&] {
    auto name = QInputDialog::getText(&win, "Save as", "New project name");
    if (!name.isEmpty())
      call("project.save", {{"name", name}});
  });
  button(top, "+ Shape", [&] {
    auto kind =
        QInputDialog::getItem(&win, "Add shape", "Primitive",
                              {"box", "sphere", "cylinder", "torus"}, 0, false);
    if (!kind.isEmpty())
      call("geometry.create_mesh",
           {{"kind", kind},
            {"id", kind + " " +
                       QString::number(QDateTime::currentMSecsSinceEpoch() %
                                       100000)}});
  });
  button(top, "Undo", [&] { call("project.undo"); });
  button(top, "Redo", [&] { call("project.redo"); });
  button(top, "Camera", [&] { refresh(true); });
  auto wire = button(top, "Wireframe", [&](bool on) {
    v->wire = on;
    v->requestUpdate();
  });
  wire->setCheckable(true);
  auto device = new QComboBox;
  device->addItems({"CPU", "GPU", "Auto", "Reference"});
#ifdef _WIN32
  device->addItem("DXR");
#elif defined(__APPLE__)
  device->addItem("Metal");
  device->setCurrentText("Auto");
#endif
  device->setToolTip("Offline rendering backend");
  top->addWidget(device);
  button(top, "Render", [&] {
    status->setText("Rendering project camera…");
    call("render.image", {{"frame", frame->value()},
                          {"backend", device->currentText().toLower()},
                          {"samples", 6},
                          {"width", 960},
                          {"height", 800}});
  })->setObjectName("primary");
  button(controls, "Transform", [&] {
    if (v->scene.stats.value(v->selected)
            .toObject()["simulation_proxy"]
            .toBool())
      return;
    if (v->selected.isEmpty())
      return;
    auto o = v->scene.doc["objects"].toObject()[v->selected].toObject();
    QDialog dialog(&win);
    dialog.setWindowTitle(v->selected);
    QFormLayout form(&dialog);
    QMap<QString, QList<QDoubleSpinBox *>> inputs;
    for (QString name : {"position", "rotation", "scale"}) {
      D p = xyz(o[name], name == "scale" ? D(1, 1, 1) : D());
      auto row = new QHBoxLayout;
      for (int k = 0; k < 3; k++) {
        auto spin = new QDoubleSpinBox;
        spin->setRange(-1000000, 1000000);
        spin->setDecimals(10);
        spin->setValue(p[k]);
        spin->setSingleStep(.1);
        row->addWidget(spin);
        inputs[name].append(spin);
      }
      form.addRow(name, row);
    }
    QDialogButtonBox bb(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form.addRow(&bb);
    QObject::connect(&bb, &QDialogButtonBox::accepted, &dialog,
                     &QDialog::accept);
    QObject::connect(&bb, &QDialogButtonBox::rejected, &dialog,
                     &QDialog::reject);
    if (dialog.exec()) {
      J args{{"id", v->selected}};
      for (auto name : inputs.keys()) {
        A values;
        for (auto spin : inputs[name])
          values.append(spin->value());
        args[name] = values;
      }
      call("scene.modify", args);
    }
  });
  button(controls, "Hide / show", [&] {
    if (v->scene.stats.value(v->selected)
            .toObject()["simulation_proxy"]
            .toBool())
      return;
    if (!v->selected.isEmpty())
      call("scene.modify", {{"id", v->selected},
                            {"hidden", !v->scene.doc["objects"]
                                            .toObject()[v->selected]
                                            .toObject()["hidden"]
                                            .toBool()}});
  });
  QTimer animation, poll;
  auto play = button(timebar, "▶   Play", [&](bool on) {
    if (on)
      animation.start(1000 / fps);
    else
      animation.stop();
  });
  play->setCheckable(true);
  QObject::connect(play, &QPushButton::toggled, [=](bool on) {
    play->setText(on ? "Ⅱ   Pause" : "▶   Play");
  });
  timebar->addWidget(frame, 1);
  timebar->addWidget(current);
  timebar->addWidget(rateLabel);
  QObject::connect(&animation, &QTimer::timeout, [&] {
    frame->setValue(frame->value() >= frame->maximum() ? frame->minimum()
                                                       : frame->value() + 1);
  });
  QObject::connect(frame, &QSlider::valueChanged, [&](int value) {
    current->setText(QString("%1  /  %2")
                         .arg(value, 3, 10, QChar('0'))
                         .arg(frame->maximum()));
    try {
      v->scene.pose(value);
      showPlume(*v);
      if (!v->scene.gas.empty()) {
        int total = 0;
        for (const auto &m : v->scene.meshes)
          total += int(m.indices.size() / 3);
        status->setText(QString("%1 viewport triangles    •    %2 gas markers  "
                                "  •    Render for volume shading")
                            .arg(total)
                            .arg(v->plume.size()));
      }
      inspect();
      for (auto &m : v->scene.meshes)
        if (!m.bones.empty() ||
            v->scene.stats[m.id].toObject()["simulation_proxy"].toBool()) {
          v->generation++;
          break;
        }
      v->requestUpdate();
    } catch (std::exception &e) {
      animation.stop();
      status->setText(e.what());
    }
  });
  QByteArray lastControl;
  QObject::connect(&poll, &QTimer::timeout, [&] {
    refresh(false);
    QFile f("data/viewer.json");
    if (!f.open(QIODevice::ReadOnly))
      return;
    auto payload = f.readAll();
    if (payload == lastControl)
      return;
    lastControl = payload;
    auto control = QJsonDocument::fromJson(payload).object();
    if (control["pid"].toInt() != QCoreApplication::applicationPid())
      return;
    if (control.contains("frame"))
      frame->setValue(control["frame"].toInt());
    if (control.contains("selected"))
      v->select(control["selected"].toString());
    if (control.contains("wire") &&
        control["wire"].toBool() != wire->isChecked())
      wire->click();
    if (control.contains("playing") &&
        control["playing"].toBool() != play->isChecked())
      play->click();
    if (control["reset_camera"].toBool())
      refresh(true);
    if (control["focus"].toBool()) {
      win.showNormal();
      win.raise();
      win.activateWindow();
    }
  });
  poll.start(500);
  refresh(true);
  win.show();
  if (app.arguments().contains("--test"))
    QTimer::singleShot(1500, &win, [&] {
      auto image = v->grab();
      image.save("data/viewport.png");
      auto screen = win.grab();
      QPainter painter(&screen);
      painter.drawImage(
          QRect(viewport->mapTo(&win, QPoint()), viewport->size()), image);
      painter.end();
      screen.save("data/ui.png");
      app.exit(image.isNull() ? 3 : 0);
    });
  return app.exec();
}
