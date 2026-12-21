#pragma once

#include <array>
#include <string>

namespace painterly {
using std::array;
using std::string;

// C++ representation of the values controlled by ParametersController.coffee.
// The browser UI, Three.js objects, and physics world remain the responsibility
// of the application hosting these settings.
struct StrokeLayerSettings {
    string strokeTexture = "stroke1";
    string objectTexture; // Empty means no object texture.
    array<float, 2> hue{0.0f, 1.0f};
    array<float, 2> saturation{0.0f, 1.0f};
    array<float, 2> luminance{0.0f, 0.5f};
    int strokeCount = 0;
    float strokeSize = 0.0f;
    float curveFactor = 1.0f;
    float specularIntensity = 2.0f;
    float specularPower = 4.0f;
    float specularMin = 0.0f;
    float specularFadeIn = 0.0f;
    bool enabled = false;
    bool enableRotation = true;
};

struct LightSettings {
    float latitudeDegrees = 0.0f;
    float longitudeDegrees = 0.0f;
    float hue = 0.0f;
    float saturation = 0.0f;
    float luminance = 2.0f;
    bool enabled = true;
};

struct ParametersController {
    string geometry = "sphere";
    array<StrokeLayerSettings, 3> layers{};
    array<LightSettings, 3> lights{};
    float borderSize = 0.1f;
    float ambient = 0.2f;

    ParametersController();

    // Values correspond to the three LayerController defaults and the three
    // LightController directions in the CoffeeScript UI.
    void resetDefaults();
};

} // namespace painterly
