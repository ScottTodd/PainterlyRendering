#include "ParametersController.hpp"

namespace painterly {
using std::size_t;

ParametersController::ParametersController() {
    resetDefaults();
}

void ParametersController::resetDefaults() {
    geometry = "sphere";
    borderSize = 0.1f;
    ambient = 0.2f;

    for (std::size_t i = 0; i < layers.size(); ++i) {
        auto& layer = layers[i];
        layer = StrokeLayerSettings{};
        layer.enabled = (i == 0);
        layer.strokeCount = 500 * (1 << i);
        layer.strokeSize = 0.3f - 0.1f * static_cast<float>(i);
        layer.curveFactor = 1.0f;
        layer.specularIntensity = 2.0f;
        layer.specularPower = 4.0f;
    }

    constexpr array<float, 3> latitudes{-30.0f, -12.0f, -50.0f};
    constexpr array<float, 3> longitudes{0.0f, -110.0f, 115.0f};
    for (size_t i = 0; i < lights.size(); ++i) {
        lights[i] = LightSettings{};
        lights[i].latitudeDegrees = latitudes[i];
        lights[i].longitudeDegrees = longitudes[i];
    }
}

} // namespace painterly
