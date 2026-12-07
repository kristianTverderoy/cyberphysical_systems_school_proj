#include "./entity/Seagull.hpp"
#include "entity/Fish.hpp"
#include "networking/TCPServer.hpp"
#include "threepp/animation/AnimationMixer.hpp"
#include "threepp/cameras/PerspectiveCamera.hpp"
#include "threepp/canvas/Canvas.hpp"
#include "threepp/canvas/Monitor.hpp"
#include "threepp/constants.hpp"
#include "threepp/controls/OrbitControls.hpp"
#include "threepp/core/Clock.hpp"
#include "threepp/extras/imgui/ImguiContext.hpp"
#include "threepp/geometries/BoxGeometry.hpp"
#include "threepp/geometries/PlaneGeometry.hpp"
#include "threepp/geometries/SphereGeometry.hpp"
#include "threepp/helpers/CameraSensor.hpp"
#include "threepp/input/KeyListener.hpp"
#include "threepp/lights/HemisphereLight.hpp"
#include "threepp/loaders/GLTFLoader.hpp"
#include "threepp/materials/MeshBasicMaterial.hpp"
#include "threepp/materials/MeshLambertMaterial.hpp"
#include "threepp/math/MathUtils.hpp"
#include "threepp/objects/Mesh.hpp"
#include "threepp/objects/TextSprite.hpp"
#include "threepp/renderers/GLRenderer.hpp"
#include "threepp/renderers/RenderTarget.hpp"
#include "threepp/scenes/Scene.hpp"
#include <cstdlib>
#include <imgui.h>
#include <iostream>
#include <memory>
#include <opencv2/core.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/opencv.hpp>

using namespace threepp;

struct TargetFish {
  bool found = false;
  float x = 0;
  float y = 0;
  float area = 0;
};

/**
 Finds the largest yellow blob in a BGR image.
 @param bgr   Full-size image in OpenCV's BGR channel order.
 */
TargetFish findClosestFish(const cv::Mat &bgr) {
  constexpr int minPixels = 3; // fish are tiny when far away

  const int width = bgr.cols;
  const int height = bgr.rows;

  cv::Mat hsv, mask;
  cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);
  cv::inRange(hsv, cv::Scalar(20, 100, 100), cv::Scalar(35, 255, 255), mask);

  cv::Mat labels, stats, centroids;
  const int count =
      cv::connectedComponentsWithStats(mask, labels, stats, centroids);

  int best = -1;
  int bestArea = minPixels - 1;
  for (int i = 1; i < count; ++i) {
    const int area = stats.at<int>(i, cv::CC_STAT_AREA);
    if (area > bestArea) {
      bestArea = area;
      best = i;
    }
  }
  if (best < 0) {
    return {};
  }
  return {
      true,
      static_cast<float>(centroids.at<double>(best, 0) / width * 2.0 - 1.0),
      static_cast<float>(centroids.at<double>(best, 1) / height * 2.0 - 1.0),
      static_cast<float>(bestArea) / (width * height)};
}

void addAxisVectors(Scene &scene) {

  const Vector3 origin(0, 0, 0);
  const float axisLength = 40.0f;

  // Create X-axis (Red)
  auto xAxis = ArrowHelper::create(Vector3(1, 0, 0), origin, axisLength,
                                   Color(0xff0000));

  // Create Y-axis (Green)
  auto yAxis = ArrowHelper::create(Vector3(0, 1, 0), origin, axisLength,
                                   Color(0x00ff00));

  // Create Z-axis (Blue)
  auto zAxis = ArrowHelper::create(Vector3(0, 0, 1), origin, axisLength,
                                   Color(0x0000ff));

  // Add arrows to scene
  scene.add(xAxis);
  scene.add(yAxis);
  scene.add(zAxis);

  // Load default font
  FontLoader fontLoader;
  auto font = fontLoader.defaultFont();

  // Create X label
  auto xLabel = TextSprite::create(font, 20.f);
  xLabel->setText("X");
  xLabel->setColor(Color(0xff0000));
  xLabel->position.set(axisLength + 10, 0, 0);

  // Create Y label
  auto yLabel = TextSprite::create(font, 20.f);
  yLabel->setText("Y");
  yLabel->setColor(Color(0x00ff00));
  yLabel->position.set(0, axisLength + 10, 0);

  // Create Z label
  auto zLabel = TextSprite::create(font, 20.f);
  zLabel->setText("Z");
  zLabel->setColor(Color(0x0000ff));
  zLabel->position.set(0, 0, axisLength + 10);

  // Add labels to scene
  scene.add(xLabel);
  scene.add(yLabel);
  scene.add(zLabel);
}

auto createSkybox() {
  auto planeGeometry = PlaneGeometry::create(100, 100);
  auto planeMaterial = MeshLambertMaterial::create();
  planeMaterial->color = Color::blue;
  planeMaterial->side = Side::Double;
  planeMaterial->transparent = true;
  planeMaterial->opacity = 0.5f;

  auto plane = Mesh::create(planeGeometry, planeMaterial);
  plane->position.x = 0;
  plane->position.y = 0;
  plane->position.z = 0;

  plane->rotateX(math::degToRad(90));

  return plane;
}

auto createWaterBox() {
  auto boxGeometry = BoxGeometry::create(60, 60, 60);
  auto materials = std::vector<std::shared_ptr<Material>>{
      MeshLambertMaterial::create(
          MeshLambertMaterial::Params{}.color(Color::brown)),
      MeshLambertMaterial::create(
          MeshLambertMaterial::Params{}.color(Color::brown)),
      MeshLambertMaterial::create(MeshLambertMaterial::Params{}
                                      .color(Color::blue)
                                      .transparent((true))
                                      .opacity(0.5f)),
      MeshLambertMaterial::create(
          MeshLambertMaterial::Params{}.color(Color::brown)),
      MeshLambertMaterial::create(
          MeshLambertMaterial::Params{}.color(Color::brown)),
      MeshLambertMaterial::create(
          MeshLambertMaterial::Params{}.color(Color::brown)),
      MeshLambertMaterial::create(
          MeshLambertMaterial::Params{}.color(Color::brown))};

  for (auto &material : materials) {
    material->side = Side::Double;
  }
  auto waterBox = Mesh::create(boxGeometry, materials);
  waterBox->position.set(0.0, -30.0, 0.0);
  return waterBox;
}

int main() {
  Canvas canvas{"Project"};
  GLRenderer renderer{canvas};
  renderer.shadowMap().enabled = true;

  auto scene = Scene::create();
  // addAxisVectors(*scene);
  auto camera = PerspectiveCamera::create(75, canvas.aspect(), 0.1f, 1000.f);
  camera->position.z = 10;

  OrbitControls controls{*camera, canvas};

  auto light = HemisphereLight::create();
  light->groundColor = Color::yellow;
  scene->add(light);

  auto box = createWaterBox();

  scene->add(box);

  // auto axesHelper = AxesHelper::create(100);
  // scene->add(axesHelper);
  GLTFLoader loader;
  auto result = loader.load("./3d/models/seagull.glb");
  if (!result) {
    std::cerr << "Failed to load model" << "\n";
    return 1;
  }
  auto &seagullModel = result->scene;
  seagullModel->position.set(0, 0.0f, 0.0);
  seagullModel->scale.set(0.1f, 0.1f, 0.1f);
  seagullModel->traverseType<Mesh>([](Mesh &m) {
    m.castShadow = true;
    m.receiveShadow = true;
  });
  scene->add(seagullModel);
  Seagull seagull(0.0, 8.0, 0.0);
  seagull.setBehaviour(Seagull::Behaviour::FlyCircularly);
  seagull.setModel(seagullModel);
  scene->add(seagull.getModel());

  ImguiFunctionalContext imgui(canvas.windowPtr(), [&] {
    ImGui::SetNextWindowPos({10, 10}, ImGuiCond_FirstUseEver);
    ImGui::Begin("Seagull controls");

    if (ImGui::Button("Reset seagull")) {
      seagull.setHungerLevel(100.f);
      seagull.setBehaviour(Seagull::Behaviour::ReturnToDefault);
    }

    if (ImGui::Button("Hunt fish")) {
      bool overrideHunger = true;
      seagull.setBehaviour(Seagull::Behaviour::DiveForFishIfHungry,
                           overrideHunger);
    }

    ImGui::End();
  });

  /**
   * Defines what incomming commands should do.
   */
  auto handleIncommingCommand = [&](const std::string &command) {
    if (command == "RESET") {
      seagull.setHungerLevel(100.f);
      seagull.setBehaviour(Seagull::Behaviour::ReturnToDefault);
    }
    if (command == "HUNT") {
      seagull.setBehaviour(Seagull::Behaviour::DiveForFishIfHungry, true);
    }
  };

  std::vector<std::shared_ptr<Fish>> fishList;
  for (int i = 0; i < 20; i++) {
    auto fish = std::make_shared<Fish>();
    fish->setBounds(-30, 30, -20, 0, -30, 30);
    fish->setRandomLocationWithinBounds();
    fish->setBehaviour(Fish::Behaviour::RandomMove);
    scene->add(fish->getMesh());
    fishList.push_back(fish);
  }

  auto sensorGeometry = SphereGeometry::create(3.0f);
  auto sensorMat = MeshBasicMaterial::create();
  sensorMat->color = Color::red;
  auto sensor = Mesh::create(sensorGeometry, sensorMat);
  sensor->position.set(0, 0.5f, 2.0f);
  seagullModel->add(sensor);

  auto seagullCamera =
      std::make_shared<threepp::PerspectiveCamera>(120.0f, 1.0f, 0.1f, 2000.0f);
  // seagullCamera->rotation.y = math::PI / 2;
  seagullModel->add(seagullCamera);

  RenderTarget::Options feedOptions;
  feedOptions.encoding = ColorSpace::sRGB;
  feedOptions.samples = 4;
  int feedHeight = 240;
  int feedWidth = 240;
  RenderTarget feed(feedWidth, feedHeight, feedOptions);

  const float size = monitor::contentScale().first;
  auto feedMaterial = SpriteMaterial::create();
  feedMaterial->map = feed.texture;
  feedMaterial->toneMapped = false;

  auto feedSprite = Sprite::create(feedMaterial);
  feedSprite->center.set(0, 0); // anchor on the sprite's bottom-left corner
  feedSprite->screenSpace = true;
  feedSprite->screenAnchor.set(0, 0); // bottom-left of the window
  feedSprite->position.set(17 * size, 17 * size, 0); // margin from the corner
  feedSprite->scale.set(feedWidth * size, feedHeight * size, 1);
  feedSprite->layers.set(1); // layer 1 only
  scene->add(feedSprite);

  camera->layers.enableAll();

  AnimationMixer mixer(*seagullModel);
  if (!result->animations.empty()) {
    mixer.clipAction(result->animations[0])->play();
  } else {
    std::cerr << "No animation in file\n";
  }

  canvas.onWindowResize([&camera, &renderer](WindowSize size) {
    camera->aspect = size.aspect();
    camera->updateProjectionMatrix();
    renderer.setSize(size);
  });

  TCPServer streamer{5000};
  std::vector<std::uint8_t> jpg;
  float sinceFrame = 1;
  float feedFrameRate = 24.0f;
  int streamHeight = 640;
  int streamWidth = 640;
  Clock clock;

  canvas.onKeyPressed([&](KeyEvent event) {
    if (event.key == Key::ESCAPE) {
      canvas.close();
    }
  });

  // Main loop
  canvas.animate([&] {
    std::string serverCommand;
    while (streamer.pollCommand(serverCommand)) {
      handleIncommingCommand(serverCommand);
    }
    const auto dt = clock.getDelta();
    mixer.update(dt);
    seagullModel->position.set(seagull.getXPos(), seagull.getYPos(),
                               seagull.getZPos());
    const Vector3 viewDirection = seagull.getViewDirection();
    constexpr float lookDown = 0.1f;
    seagullCamera->lookAt(
        Vector3(seagull.getXPos() + viewDirection.x,
                seagull.getYPos() + viewDirection.y - lookDown,
                seagull.getZPos() + viewDirection.z));

    // rendering related to the seagull camera if it exists.
    if (seagullCamera) {
      renderer.setRenderTarget(&feed);
      renderer.render(*scene, *seagullCamera);
      renderer.setRenderTarget(nullptr);
      sinceFrame += dt;
      if (sinceFrame >= 1.f / feedFrameRate) {
        sinceFrame = 0;
        renderer.copyTextureToImage(*feed.texture);
        const auto &data = feed.texture->image().data();
        const int channels =
            static_cast<int>(data.size()) / (feedWidth * feedHeight);
        if (channels == 3 || channels == 4) {
          cv::Mat raw(feedHeight, feedWidth, channels == 4 ? CV_8UC4 : CV_8UC3,
                      const_cast<unsigned char *>(data.data()));
          cv::Mat bgr;

          cv::cvtColor(raw, bgr,
                       channels == 4 ? cv::COLOR_RGBA2BGR : cv::COLOR_RGB2BGR);

          cv::flip(bgr, bgr, 0);

          // static bool saved = false;
          // if (!saved) {
          //   saved = true;
          //   cv::Mat hsv, mask;
          //   cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);
          //   cv::inRange(hsv, cv::Scalar(20, 100, 100), cv::Scalar(35, 255,
          //   255),
          //               mask);
          //   cv::imwrite("debug_frame.png", bgr); // what the camera sees
          //   cv::imwrite("debug_mask.png", mask); // white = counted as yellow
          //   const cv::Vec3b centre =
          //       hsv.at<cv::Vec3b>(hsv.rows / 2, hsv.cols / 2);
          //   std::cout << "centre pixel HSV: " << int(centre[0]) << " "
          //             << int(centre[1]) << " " << int(centre[2]) << "\n";
          // }
          if (seagull.getHungerLevel() < 50.f) {
            if (!seagull.isSeagullHunting()) {
              seagull.setBehaviour(Seagull::Behaviour::DiveForFishIfHungry);
            }
            const TargetFish target = findClosestFish(bgr);
            if (!target.found) {
              seagull.setBehaviour(Seagull::Behaviour::ReturnToDefault);
            }

            seagull.setFishTarget(target.found, target.x, target.y);
          }
          for (auto &fish : fishList) {
            if (std::abs(seagull.getXPos() - fish->getX()) < 3.f &&
                std::abs(seagull.getYPos() - fish->getY()) < 3.f &&
                std::abs(seagull.getZPos() - fish->getZ()) < 3.f) {
              fish->getMesh()->removeFromParent();
              fish->gotEaten();

              seagull.setHungerLevel(50.f);
            }
          }
          if (seagull.getHungerLevel() > 50) {
            seagull.setBehaviour(Seagull::Behaviour::ReturnToDefault);
          }
          // streams the feed to tcp clients.
          cv::Mat streamFrame;
          cv::resize(bgr, streamFrame, cv::Size(streamWidth, streamHeight), 0,
                     0, cv::INTER_AREA);
          cv::imencode(".jpg", streamFrame, jpg,
                       {cv::IMWRITE_JPEG_QUALITY, 80});
          streamer.broadcast(jpg);
        }
      }
    }
    renderer.render(*scene, *camera);
    imgui.render();
  });
}
