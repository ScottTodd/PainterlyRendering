#include "ObjModel.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {

void check(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

template <std::size_t Width>
std::array<double, Width> readVector(std::istringstream& record) {
    std::array<double, Width> values{};
    for (auto& value : values) check(bool(record >> value), "invalid reference attribute");
    return values;
}

template <std::size_t Width>
void compare(const std::array<float, Width>& actual, const std::array<double, Width>& expected) {
    for (std::size_t i = 0; i < Width; ++i) {
        const double tolerance = std::max<double>(std::numeric_limits<float>::denorm_min(),
            std::abs(expected[i]) * std::numeric_limits<float>::epsilon());
        check(std::abs(actual[i] - expected[i]) <= tolerance, "corner attribute mismatch");
    }
}

void testAsset(const std::filesystem::path& path) {
    struct Counts {
        std::size_t positions, triangles, degenerate;
    };
    const std::map<std::string, Counts> expected{
        {"android", {3312, 6464, 0}}, {"bunny", {8708, 17400, 0}},
        {"lamp", {7084, 5152, 0}}, {"pool", {40610, 63648, 0}},
        {"quad", {4, 2, 0}}, {"sphere", {2452, 4900, 0}},
        {"teapot", {6640, 12672, 0}}, {"watertower", {3853, 2188, 60}},
    };
    const auto name = path.stem().string();
    const auto counts = expected.at(name);
    const auto mesh = painterly::loadObjModel(path);
    check(mesh.sourcePositionCount == counts.positions, "source position count");
    check(mesh.indices.size() == counts.triangles * 3, "index count");
    check(mesh.hasUVs == (name != "android"), "model UV presence");

    // Independent reader for the generated OBJ's positive, one-based indices.
    std::ifstream input(path);
    check(bool(input), "cannot open reference OBJ");
    std::vector<std::array<double, 3>> positions, normals;
    std::vector<std::array<double, 2>> uvs;
    std::map<std::array<std::size_t, 3>, std::size_t> unified;
    std::size_t corner = 0;
    std::size_t degenerate = 0;
    for (std::string line; std::getline(input, line);) {
        std::istringstream record(line);
        std::string type;
        record >> type;
        if (type == "v") positions.push_back(readVector<3>(record));
        if (type == "vn") normals.push_back(readVector<3>(record));
        if (type == "vt") uvs.push_back(readVector<2>(record));
        if (type != "f") continue;
        std::array<std::array<double, 3>, 3> triangle{};
        for (auto& position : triangle) {
            std::string token;
            check(bool(record >> token), "missing reference corner");
            const auto first = token.find('/');
            const auto last = token.rfind('/');
            const auto p = std::stoul(token.substr(0, first));
            const auto n = std::stoul(token.substr(last + 1));
            const auto u = last == first + 1 ? 0 : std::stoul(token.substr(first + 1, last - first - 1));
            check((u != 0) == mesh.hasUVs, "corner UV presence");
            const auto index = mesh.indices.at(corner++);
            const auto key = std::array<std::size_t, 3>{p, n, u};
            const auto entry = unified.try_emplace(key, unified.size()).first;
            check(index == entry->second, "unified index or corner order");
            const auto& vertex = mesh.vertices.at(index);
            position = positions.at(p - 1);
            compare(vertex.position, position);
            compare(vertex.normal, normals.at(n - 1));
            compare(vertex.uv, u ? uvs.at(u - 1) : std::array<double, 2>{});
        }
        std::array<double, 3> a{}, b{};
        for (std::size_t i = 0; i < 3; ++i) {
            a[i] = triangle[1][i] - triangle[0][i];
            b[i] = triangle[2][i] - triangle[0][i];
        }
        if (a[1] * b[2] == a[2] * b[1] && a[2] * b[0] == a[0] * b[2] &&
            a[0] * b[1] == a[1] * b[0]) ++degenerate;
    }
    check(corner == mesh.indices.size(), "compared corner count");
    check(unified.size() == mesh.vertices.size(), "unified vertex count");
    check(degenerate == counts.degenerate, "zero-area triangle count");
    std::cout << name << ": " << mesh.sourcePositionCount << " positions, "
              << mesh.vertices.size() << " unified vertices, " << corner / 3
              << " triangles, " << corner << " indices, " << degenerate << " degenerate\n";
}

void expectFailure(const std::filesystem::path& path, std::string_view reason) {
    try {
        painterly::loadObjModel(path);
    } catch (const std::runtime_error& error) {
        check(std::string_view(error.what()).find(reason) != std::string_view::npos, error.what());
        check(std::string_view(error.what()).find(path.string()) != std::string_view::npos,
              "diagnostic omits source path");
        return;
    }
    throw std::runtime_error("invalid fixture was accepted");
}

void testFixtures(const std::filesystem::path& directory) {
    const std::string base = "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvn 0 0 1\nvn 0 0 -1\n";
    const auto fixture = directory / "cpu-model-fixture.obj";
    const auto write = [&](const std::string& text) {
        std::ofstream output(fixture);
        output << text;
        output.close();
        check(bool(output), "cannot write fixture");
    };
    write(base + "f 1/1/1 2/1/1 3/1/1\nf 1/2/1 2/1/1 3/1/1\n"
          "g next\nf -3/1/2 -2/1/1 -1/1/1\n");
    const auto seams = painterly::loadObjModel(fixture);
    check(seams.hasUVs && seams.vertices.size() == 5, "UV seam and normal discontinuity");
    check(seams.indices == std::vector<std::uint32_t>{0, 1, 2, 3, 1, 2, 4, 1, 2}, "fixture indices");
    check(seams.vertices[0].uv == std::array<float, 2>{0, 0} &&
          seams.vertices[3].uv == std::array<float, 2>{1, 0} &&
          seams.vertices[4].normal == std::array<float, 3>{0, 0, -1}, "fixture attributes");
    write(base + "f 1//1 2//1 3//1\n");
    const auto absent = painterly::loadObjModel(fixture);
    check(!absent.hasUVs && absent.vertices[0].uv == std::array<float, 2>{0, 0}, "absent UV");

    const std::pair<std::string, std::string_view> invalid[] = {
        {"", "empty triangle geometry"},
        {base, "empty triangle geometry"},
        {base + "f 1 2 3\n", "missing required normal"},
        {base + "f 1/1/1 2//1 3/1/1\n", "incomplete UV coverage"},
        {base + "f 1//1 2//1 4//1\n", "invalid position index"},
        {base + "f 1//3 2//1 3//1\n", "invalid normal index"},
        {base + "f 1/3/1 2/1/1 3/1/1\n", "invalid UV index"},
        {base + "f 1/0/1 2/1/1 3/1/1\n", "invalid face index"},
        {base + "f 1//1 2//1 x//1\n", "invalid face index"},
        {base + "f 1//1 2//1\n", "expected a triangle"},
        {base + "f 1//1 2//1 3//1 1//1\n", "expected a triangle"},
        {base + "v nan 0 0\nf 1//1 2//1 3//1\n", "non-finite"},
        {base + "vt inf 0\nf 1//1 2//1 3//1\n", "non-finite"},
        {base + "vn 1e40 0 0\nf 1//1 2//1 3//1\n", "out-of-range"},
    };
    for (const auto& [text, reason] : invalid) {
        write(text);
        expectFailure(fixture, reason);
    }
    std::filesystem::remove(fixture);
    expectFailure(fixture, "cannot open OBJ");
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string_view(argv[1]) == "--fixtures") testFixtures(argv[2]);
        else if (argc == 2) testAsset(argv[1]);
        else throw std::runtime_error("expected an asset path or --fixtures DIRECTORY");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
