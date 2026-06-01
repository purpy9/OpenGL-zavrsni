#include "Asset.h"
#include "ModelAsset.h"
#include "ModelLoader.h"

#include "../Engine/Logger.h"

#include <unordered_map>

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"
#define UFBX_IMPLEMENTATION
#include "ufbx.h"

std::shared_ptr<Asset> GltfLoader::load(const std::string& path) {
    cgltf_options options = {};
    cgltf_data* data = nullptr;

    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success ||
        cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success) {
        cgltf_free(data);
        MANGO_CORE_ERROR << "Failed to load glTF file: " << path << "\n";
        return nullptr;
    }

    auto modelAsset = std::make_shared<ModelAsset>();
    modelAsset->path = path;

    // Reserve space based on mesh count
    size_t estimatedMeshCount = 0;
    for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
        estimatedMeshCount += data->meshes[mi].primitives_count;
    }
    modelAsset->meshes.reserve(estimatedMeshCount);

    for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
        cgltf_mesh* cmesh = &data->meshes[mi];

        for (cgltf_size pi = 0; pi < cmesh->primitives_count; ++pi) {
            cgltf_primitive* prim = &cmesh->primitives[pi];

            // Find accessors
            cgltf_accessor* posAcc = nullptr;
            cgltf_accessor* normAcc = nullptr;
            cgltf_accessor* uvAcc = nullptr;

            for (cgltf_size ai = 0; ai < prim->attributes_count; ++ai) {
                cgltf_attribute* attr = &prim->attributes[ai];
                switch (attr->type) {
                case cgltf_attribute_type_position: posAcc = attr->data; break;
                case cgltf_attribute_type_normal: normAcc = attr->data; break;
                case cgltf_attribute_type_texcoord:
                    if (attr->index == 0) uvAcc = attr->data;
                    break;
                default: break;
                }
            }

            if (!posAcc) continue;

            ModelAsset::Mesh assetMesh;
            assetMesh.name = cmesh->name ? std::string(cmesh->name) : "Mesh_" + std::to_string(mi) + "_" + std::to_string(pi);

            // Use unordered_map for vertex deduplication
            std::unordered_map<ModelAsset::Vertex, uint32_t> uniqueVertices;
            uniqueVertices.reserve(posAcc->count);

            assetMesh.vertices.reserve(posAcc->count);

            // Handle indexed geometry
            if (prim->indices) {
                assetMesh.indices.reserve(prim->indices->count);

                for (cgltf_size ii = 0; ii < prim->indices->count; ++ii) {
                    cgltf_size vi = cgltf_accessor_read_index(prim->indices, ii);

                    ModelAsset::Vertex vertex = {};
                    cgltf_accessor_read_float(posAcc, vi, &vertex.Position.x, 3);
                    if (normAcc) cgltf_accessor_read_float(normAcc, vi, &vertex.Normal.x, 3);
                    if (uvAcc) {
                        cgltf_accessor_read_float(uvAcc, vi, &vertex.TexCoords.x, 2);
                        vertex.TexCoords.y = 1.0f - vertex.TexCoords.y;
                    }

                    // Deduplicate
                    auto it = uniqueVertices.find(vertex);
                    if (it != uniqueVertices.end()) {
                        assetMesh.indices.push_back(it->second);
                    }
                    else {
                        uint32_t newIndex = static_cast<uint32_t>(assetMesh.vertices.size());
                        assetMesh.vertices.push_back(vertex);
                        uniqueVertices[vertex] = newIndex;
                        assetMesh.indices.push_back(newIndex);
                    }
                }
            }
            else {
                // Non-indexed geometry
                assetMesh.indices.reserve(posAcc->count);

                for (cgltf_size vi = 0; vi < posAcc->count; ++vi) {
                    ModelAsset::Vertex vertex = {};
                    cgltf_accessor_read_float(posAcc, vi, &vertex.Position.x, 3);
                    if (normAcc) cgltf_accessor_read_float(normAcc, vi, &vertex.Normal.x, 3);
                    if (uvAcc) {
                        cgltf_accessor_read_float(uvAcc, vi, &vertex.TexCoords.x, 2);
                        vertex.TexCoords.y = 1.0f - vertex.TexCoords.y;
                    }

                    // Deduplicate even for non-indexed meshes
                    auto it = uniqueVertices.find(vertex);
                    if (it != uniqueVertices.end()) {
                        assetMesh.indices.push_back(it->second);
                    }
                    else {
                        uint32_t newIndex = static_cast<uint32_t>(assetMesh.vertices.size());
                        assetMesh.vertices.push_back(vertex);
                        uniqueVertices[vertex] = newIndex;
                        assetMesh.indices.push_back(newIndex);
                    }
                }
            }

            // Shrink to fit
            assetMesh.vertices.shrink_to_fit();
            assetMesh.indices.shrink_to_fit();

            MANGO_CORE_TRACE << "Loaded mesh '" << assetMesh.name << "': "
                << assetMesh.vertices.size() << " vertices, "
                << assetMesh.indices.size() / 3 << " triangles" << "\n";

            modelAsset->meshes.push_back(std::move(assetMesh));
        }
    }

    cgltf_free(data);

    if (modelAsset->meshes.empty()) {
        MANGO_CORE_WARN << "Warning: No valid meshes found in glTF file: " << path << "\n";
        return nullptr;
    }

    MANGO_CORE_INFO << "Successfully loaded GLTF: " << path
        << " (" << modelAsset->meshes.size() << " meshes)" << "\n";

    return std::static_pointer_cast<Asset>(modelAsset);
}

std::shared_ptr<Asset> ObjLoader::load(const std::string& path) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, path.c_str())) {
        MANGO_CORE_ERROR << "Failed to load OBJ file: " << path << "\n";
        MANGO_CORE_ERROR << "Error: " << err << "\n";
        return nullptr;
    }

    if (!warn.empty()) {
        MANGO_CORE_WARN << "OBJ loader warning: " << warn << "\n";
    }

    auto modelAsset = std::make_shared<ModelAsset>();
    modelAsset->path = path;
    modelAsset->meshes.reserve(shapes.size());

    for (const auto& shape : shapes) {
        ModelAsset::Mesh mesh;
        mesh.name = shape.name.empty() ? "Unnamed_Mesh" : shape.name;

        // Use unordered_map for O(1) vertex deduplication
        std::unordered_map<ModelAsset::Vertex, uint32_t> uniqueVertices;
        uniqueVertices.reserve(shape.mesh.indices.size());

        mesh.indices.reserve(shape.mesh.indices.size());
        mesh.vertices.reserve(shape.mesh.indices.size() / 2);

        for (const auto& index : shape.mesh.indices) {
            ModelAsset::Vertex vertex = {};

            // Position (always present)
            if (index.vertex_index >= 0) {
                vertex.Position = {
                    attrib.vertices[3 * index.vertex_index + 0],
                    attrib.vertices[3 * index.vertex_index + 1],
                    attrib.vertices[3 * index.vertex_index + 2]
                };
            }

            // Normal (optional)
            if (index.normal_index >= 0) {
                vertex.Normal = {
                    attrib.normals[3 * index.normal_index + 0],
                    attrib.normals[3 * index.normal_index + 1],
                    attrib.normals[3 * index.normal_index + 2]
                };
            }
            else {
                vertex.Normal = glm::vec3(0.0f, 1.0f, 0.0f);
            }

            // Texture coordinates (optional, flip V for OpenGL)
            if (index.texcoord_index >= 0) {
                vertex.TexCoords = {
                    attrib.texcoords[2 * index.texcoord_index + 0],
                    attrib.texcoords[2 * index.texcoord_index + 1]
                };
            }
            else {
                vertex.TexCoords = glm::vec2(0.0f, 0.0f);
            }

            // Deduplicate vertices using hash map
            auto it = uniqueVertices.find(vertex);
            if (it != uniqueVertices.end()) {
                mesh.indices.push_back(it->second);
            }
            else {
                uint32_t newIndex = static_cast<uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back(vertex);
                uniqueVertices[vertex] = newIndex;
                mesh.indices.push_back(newIndex);
            }
        }

        // Shrink to fit
        mesh.vertices.shrink_to_fit();
        mesh.indices.shrink_to_fit();

        MANGO_CORE_TRACE << "Loaded mesh '" << mesh.name << "': "
            << mesh.vertices.size() << " vertices, "
            << mesh.indices.size() / 3 << " triangles" << "\n";

        modelAsset->meshes.push_back(std::move(mesh));
    }

    if (modelAsset->meshes.empty()) {
        MANGO_CORE_ERROR << "Warning: No valid meshes found in OBJ file: " << path << "\n";
        return nullptr;
    }

    MANGO_CORE_INFO << "Successfully loaded OBJ model: " << path
        << " (" << modelAsset->meshes.size() << " meshes)" << "\n";

    return std::static_pointer_cast<Asset>(modelAsset);
}

std::shared_ptr<Asset> FbxLoader::load(const std::string& path) {
    ufbx_load_opts opts = {};
    opts.target_axes = ufbx_axes_right_handed_y_up;
    opts.target_unit_meters = 1.0f;
    opts.ignore_missing_external_files = true;
    opts.load_external_files = false;
    opts.skip_skin_vertices = true;

    ufbx_error error;
    ufbx_scene* scene = ufbx_load_file(path.c_str(), &opts, &error);

    if (!scene) {
        MANGO_CORE_ERROR << "Failed to load FBX file: " << path << "\n";
        MANGO_CORE_ERROR << "Error: " << error.description.data << "\n";
        return nullptr;
    }

    auto modelAsset = std::make_shared<ModelAsset>();
    modelAsset->path = path;
    modelAsset->meshes.reserve(scene->meshes.count);

    for (size_t meshIdx = 0; meshIdx < scene->meshes.count; ++meshIdx) {
        const ufbx_mesh* fbxMesh = scene->meshes.data[meshIdx];

        if (fbxMesh->num_triangles == 0) continue;

        ModelAsset::Mesh mesh;
        mesh.name = fbxMesh->name.data ? std::string(fbxMesh->name.data) : "Mesh_" + std::to_string(meshIdx);

        std::unordered_map<ModelAsset::Vertex, uint32_t> uniqueVertices;
        uniqueVertices.reserve(fbxMesh->num_triangles * 3);

        mesh.indices.reserve(fbxMesh->num_triangles * 3);
        mesh.vertices.reserve(fbxMesh->num_triangles * 3 / 2);

        size_t numTriIndices = fbxMesh->max_face_triangles * 3;
        std::vector<uint32_t> triIndices(numTriIndices);

        for (size_t faceIdx = 0; faceIdx < fbxMesh->num_faces; ++faceIdx) {
            const ufbx_face& face = fbxMesh->faces.data[faceIdx];
            uint32_t numTris = ufbx_triangulate_face(triIndices.data(), numTriIndices, fbxMesh, face);

            for (uint32_t triIdx = 0; triIdx < numTris; ++triIdx) {
                for (uint32_t cornerIdx = 0; cornerIdx < 3; ++cornerIdx) {
                    uint32_t index = triIndices[triIdx * 3 + cornerIdx];

                    ModelAsset::Vertex vertex = {};

                    ufbx_vec3 pos = ufbx_get_vertex_vec3(&fbxMesh->vertex_position, index);
                    vertex.Position = glm::vec3(pos.x, pos.y, pos.z);

                    if (fbxMesh->vertex_normal.exists) {
                        ufbx_vec3 norm = ufbx_get_vertex_vec3(&fbxMesh->vertex_normal, index);
                        vertex.Normal = glm::vec3(norm.x, norm.y, norm.z);
                    }
                    else {
                        vertex.Normal = glm::vec3(0.0f, 1.0f, 0.0f);
                    }

                    if (fbxMesh->vertex_uv.exists) {
                        ufbx_vec2 uv = ufbx_get_vertex_vec2(&fbxMesh->vertex_uv, index);
                        vertex.TexCoords = glm::vec2(uv.x, uv.y);
                    }
                    else {
                        vertex.TexCoords = glm::vec2(0.0f, 0.0f);
                    }

                    auto it = uniqueVertices.find(vertex);
                    if (it != uniqueVertices.end()) {
                        mesh.indices.push_back(it->second);
                    }
                    else {
                        uint32_t newIndex = static_cast<uint32_t>(mesh.vertices.size());
                        mesh.vertices.push_back(vertex);
                        uniqueVertices[vertex] = newIndex;
                        mesh.indices.push_back(newIndex);
                    }
                }
            }
        }

        mesh.vertices.shrink_to_fit();
        mesh.indices.shrink_to_fit();

        MANGO_CORE_TRACE << "Loaded mesh '" << mesh.name << "': "
            << mesh.vertices.size() << " vertices, "
            << mesh.indices.size() / 3 << " triangles" << "\n";

        modelAsset->meshes.push_back(std::move(mesh));
    }

    ufbx_free_scene(scene);

    if (modelAsset->meshes.empty()) {
        MANGO_CORE_WARN << "Warning: No valid meshes found in FBX file: " << path << "\n";
        return nullptr;
    }

    MANGO_CORE_INFO << "Successfully loaded FBX model: " << path
        << " (" << modelAsset->meshes.size() << " meshes)" << "\n";

    return std::static_pointer_cast<Asset>(modelAsset);
}