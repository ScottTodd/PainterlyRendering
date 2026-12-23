#include "ObjModel.hpp"

#include <tiny_obj_loader.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace painterly {
namespace {

template <typename Number>
bool parseNumber(std::string_view token, Number& value) {
    if (token.starts_with('+')) {
        token.remove_prefix(1);
        if (token.starts_with('-')) return false;
    }
    if (token.empty()) return false;
    const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), value);
    return error == std::errc{} && end == token.data() + token.size();
}

bool validIndex(std::string_view token) {
    int value{};
    return parseNumber(token, value) && value != 0;
}

bool validCorner(std::string_view token) {
    const auto first = token.find('/');
    if (!validIndex(token.substr(0, first))) return false;
    if (first == token.npos) return true;
    token.remove_prefix(first + 1);
    const auto second = token.find('/');
    if (second == token.npos) return validIndex(token);
    return (second == 0 || validIndex(token.substr(0, second))) &&
        validIndex(token.substr(second + 1));
}

// Upstream can turn malformed numbers into zero or skip short faces.
std::size_t validateGeometryText(std::string& text) {
    if (text.find('\0') != text.npos) throw std::runtime_error("embedded NUL in OBJ");
    std::istringstream input(text);
    std::size_t lineNumber = 0;
    std::size_t lineOffset = 0;
    std::size_t triangles = 0;
    for (std::string line; std::getline(input, line);) {
        ++lineNumber;
        const auto lineLength = line.size();
        if (const auto comment = line.find('#'); comment != line.npos) {
            std::fill_n(text.begin() + lineOffset + comment, lineLength - comment, ' ');
            line.resize(comment);
        }
        lineOffset += lineLength + 1;
        std::istringstream record(line);
        std::string type;
        record >> type;
        if (type != "v" && type != "vn" && type != "vt" && type != "f") continue;
        const auto fail = [&](const char* reason) {
            throw std::runtime_error("line " + std::to_string(lineNumber) + ": " + reason);
        };
        int count = 0;
        for (std::string token; record >> token;) {
            ++count;
            if (type == "f") {
                if (!validCorner(token)) fail("invalid face index");
            } else {
                double value{};
                if (!parseNumber(token, value) || !std::isfinite(value) ||
                    std::abs(value) > std::numeric_limits<float>::max()) {
                    fail("invalid, non-finite, or out-of-range vertex attribute");
                }
            }
        }
        if (count != (type == "vt" ? 2 : 3)) {
            fail(type == "f" ? "expected a triangle" : "incorrect attribute component count");
        }
        if (type == "f") ++triangles;
    }
    return triangles;
}

template <std::size_t Width>
std::array<float, Width> attribute(const std::vector<tinyobj::real_t>& data, int index,
                                  const char* name) {
    if (index < 0 || static_cast<std::size_t>(index) >= data.size() / Width) {
        throw std::runtime_error(std::string("invalid ") + name + " index");
    }
    std::array<float, Width> result{};
    const auto offset = static_cast<std::size_t>(index) * Width;
    for (std::size_t i = 0; i < Width; ++i) {
        const auto value = data[offset + i];
        if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max()) {
            throw std::runtime_error(std::string("non-finite or out-of-range ") + name);
        }
        result[i] = static_cast<float>(value);
    }
    return result;
}

} // namespace

ObjModel loadObjModel(const std::filesystem::path& path) {
    try {
        std::ifstream input(path, std::ios::binary);
        if (!input) throw std::runtime_error("cannot open OBJ");
        std::ostringstream contents;
        contents << input.rdbuf();
        if (input.bad() || contents.bad()) throw std::runtime_error("cannot read OBJ");
        auto text = contents.str();
        const auto triangleCount = validateGeometryText(text);
        if (triangleCount == 0) throw std::runtime_error("empty triangle geometry");
        if (triangleCount > std::numeric_limits<std::uint32_t>::max() / 3) {
            throw std::runtime_error("too many triangle indices");
        }

        tinyobj::ObjReaderConfig config;
        config.triangulate = false;
        config.vertex_color = false;
        tinyobj::ObjReader reader;
        if (!reader.ParseFromString(text, "", config)) {
            throw std::runtime_error("invalid OBJ: " + reader.Error());
        }

        const auto& source = reader.GetAttrib();
        ObjModel model;
        model.sourcePositionCount = source.vertices.size() / 3;
        model.indices.reserve(triangleCount * 3);
        std::map<std::array<int, 3>, std::uint32_t> vertexIndices;
        std::optional<bool> uvCoverage;
        for (const auto& shape : reader.GetShapes()) {
            if (shape.mesh.indices.size() != shape.mesh.num_face_vertices.size() * 3) {
                throw std::runtime_error("invalid triangle geometry");
            }
            for (const auto& corner : shape.mesh.indices) {
                if (corner.normal_index == -1) throw std::runtime_error("missing required normal");
                const bool hasUV = corner.texcoord_index != -1;
                if (uvCoverage && *uvCoverage != hasUV) {
                    throw std::runtime_error("incomplete UV coverage");
                }
                uvCoverage = hasUV;
                const std::array key{corner.vertex_index, corner.normal_index, corner.texcoord_index};
                const auto [entry, inserted] = vertexIndices.try_emplace(
                    key, static_cast<std::uint32_t>(model.vertices.size()));
                if (inserted) {
                    ModelVertex vertex{
                        attribute<3>(source.vertices, corner.vertex_index, "position"),
                        attribute<3>(source.normals, corner.normal_index, "normal"),
                    };
                    if (hasUV) vertex.uv = attribute<2>(source.texcoords, corner.texcoord_index, "UV");
                    model.vertices.push_back(vertex);
                }
                model.indices.push_back(entry->second);
            }
        }
        if (model.indices.size() != triangleCount * 3) {
            throw std::runtime_error("parsed triangle count differs from source");
        }
        model.hasUVs = uvCoverage.value_or(false);
        return model;
    } catch (const std::exception& error) {
        throw std::runtime_error(path.string() + ": " + error.what());
    }
}

} // namespace painterly
