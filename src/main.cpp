#include "Application.hpp"
#include "Resource/GltfLoader.hpp"

#include "RendererConfig.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    try {
        if (argc == 3 && std::string_view{argv[1]} == "--gltf-check") {
            const auto asset = vr::loadGltf(std::filesystem::canonical(argv[2]));
            std::cout << "nodes=" << asset.nodes.size() << " meshes=" << asset.meshes.size()
                      << " materials=" << asset.materials.size()-1 << " images=" << asset.images.size()
                      << " generated=" << asset.generatedNormals << "/" << asset.generatedTangents << '\n';
            for (const auto& n : asset.nodes) if (n.mesh) {
                const auto& m = asset.meshes.at(*n.mesh);
                std::cout << "mesh=" << *n.mesh << " primitives=" << m.primitives.size()
                          << " indices=" << m.indices.size() << " origin=" << n.world[3].x << ','
                          << n.world[3].y << ',' << n.world[3].z << " determinant="
                          << glm::determinant(glm::mat3(n.world)) << '\n';
            }
            return EXIT_SUCCESS;
        }
        if (argc == 3 && std::string_view{argv[1]} == "--material-test") {
            vr::Application application(vr::ScenePreset::Gltf, argv[2]);
            application.run(160, false, 0, false, false, false, false, true);
            return EXIT_SUCCESS;
        }
        if (argc > 1 && std::string_view{argv[1]} == "--instance-benchmark") {
            const std::string_view size = argc == 4 ? argv[2] : "";
            if ((size != "100" && size != "1000") || !argv[3][0] || std::filesystem::exists(argv[3])) {
                std::cerr << "Usage: VulkanRenderer --instance-benchmark 100|1000 NEW.csv\n";
                return EXIT_FAILURE;
            }
            vr::Application application(vr::ScenePreset::Instances);
            application.runInstanceTest(size == "100" ? 100U : 1000U, argv[3]);
            return EXIT_SUCCESS;
        }
        if (argc > 1 && std::string_view{argv[1]} == "--instance-test") {
            const std::string_view size = argc == 3 ? argv[2] : "";
            if (size != "100" && size != "1000") {
                std::cerr << "Usage: VulkanRenderer --instance-test 100|1000\n";
                return EXIT_FAILURE;
            }
            vr::Application application(vr::ScenePreset::Instances);
            application.runInstanceTest(size == "100" ? 100U : 1000U);
            return EXIT_SUCCESS;
        }
        std::filesystem::path file;
        bool smokeTest = false;
        bool validationTest = false;
        bool sceneTest = false;
        bool demo = false;
        bool sunTest = false;
        bool shadowTest = false;
        for (int index = 1; index < argc; ++index) {
            if (std::string_view{argv[index]} == "--debug-test" && argc != 2) {
                std::cerr << "Use --debug-test alone\n";
                return EXIT_FAILURE;
            }
            if (std::string_view{argv[index]} == "--scene") {
                if (!file.empty() || ++index >= argc || !*argv[index])
                    throw std::runtime_error("Expected one --scene FILE");
                file = argv[index];
                if (file.extension() != ".gltf" && file.extension() != ".glb")
                    throw std::runtime_error("Expected .gltf or .glb");
            } else if (std::string_view{argv[index]} == "--smoke-test") {
                smokeTest = true;
            } else if (std::string_view{argv[index]} == "--validation-test") {
                validationTest = true;
            } else if (std::string_view{argv[index]} == "--scene-test") {
                sceneTest = true;
            } else if (std::string_view{argv[index]} == "--demo") {
                demo = true;
            } else if (std::string_view{argv[index]} == "--sun-test") {
                sunTest = true;
            } else if (std::string_view{argv[index]} == "--shadow-test") {
                shadowTest = true;
            } else if (std::string_view{argv[index]} == "--instance-benchmark") {
                std::cerr << "Use --instance-benchmark alone with a count and output path\n";
                return EXIT_FAILURE;
            } else if (std::string_view{argv[index]} == "--instance-test") {
                std::cerr << "--instance-test must be used alone with 100 or 1000\n";
                return EXIT_FAILURE;
            } else if (std::string_view{argv[index]} != "--debug-test") {
                throw std::runtime_error("Unknown option: " + std::string(argv[index]));
            }
        }
        if ((sunTest || shadowTest) && (demo || smokeTest || sceneTest || validationTest || (sunTest && shadowTest))) {
            std::cerr << "Each lighting test requires the default estate and fixed window size\n";
            return EXIT_FAILURE;
        }
        const bool debugTest = argc == 2 && std::string_view{argv[1]} == "--debug-test";
        if (!file.empty() && (demo || sceneTest || sunTest || shadowTest || (smokeTest && validationTest)))
            throw std::runtime_error("Use --scene FILE alone or with one of --smoke-test, --validation-test");
        vr::Application application(!file.empty() ? vr::ScenePreset::Gltf :
            demo || sceneTest ? vr::ScenePreset::Demo : vr::ScenePreset::Estate, file);
        const auto frames = debugTest ? 200U : shadowTest ? 200U : sunTest ? 60U :
            (smokeTest || sceneTest) ? vr::config::smokeTestFrames : 0U;
        application.run(frames,
                        debugTest || smokeTest || validationTest || sceneTest,
                        validationTest ? vr::config::validationTestSeconds : 0.0F,
                        sceneTest, sunTest, shadowTest, debugTest);
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
