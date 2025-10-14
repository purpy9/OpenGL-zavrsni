#include "ModelLoader.h"
#include <map>
#include <iostream>

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"
#define UFBX_IMPLEMENTATION
#include "ufbx.h"

std::shared_ptr<Asset> GltfLoader::load(const std::string& path) {
    auto modelAsset = std::make_shared<ModelAsset>();
    modelAsset->path = path;
    cgltf_options options = {};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success ||
        cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success) {
        cgltf_free(data);
        std::cerr << "Failed to load glTF file: " << path << std::endl;
        return nullptr;
    }

    for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
        cgltf_mesh* cmesh = &data->meshes[mi];
        for (cgltf_size pi = 0; pi < cmesh->primitives_count; ++pi) {
            cgltf_primitive* prim = &cmesh->primitives[pi];
            ModelAsset::Mesh assetMesh;
            cgltf_accessor* posAcc = nullptr, * normAcc = nullptr, * uvAcc = nullptr;
            for (cgltf_size ai = 0; ai < prim->attributes_count; ++ai) {
                cgltf_attribute* attr = &prim->attributes[ai];
                if (attr->type == cgltf_attribute_type_position) posAcc = attr->data;
                if (attr->type == cgltf_attribute_type_normal) normAcc = attr->data;
                if (attr->type == cgltf_attribute_type_texcoord) uvAcc = attr->data;
            }
            if (!posAcc) continue;
            assetMesh.vertices.resize(posAcc->count);
            for (cgltf_size vi = 0; vi < posAcc->count; ++vi) {
                cgltf_accessor_read_float(posAcc, vi, &assetMesh.vertices[vi].Position.x, 3);
                if (normAcc) cgltf_accessor_read_float(normAcc, vi, &assetMesh.vertices[vi].Normal.x, 3);
                if (uvAcc) cgltf_accessor_read_float(uvAcc, vi, &assetMesh.vertices[vi].TexCoords.x, 2);
            }
            if (prim->indices) {
                assetMesh.indices.resize(prim->indices->count);
                for (cgltf_size ii = 0; ii < prim->indices->count; ++ii)
                    assetMesh.indices[ii] = (uint32_t)cgltf_accessor_read_index(prim->indices, ii);
            }
            else {
                assetMesh.indices.resize(posAcc->count);
                for (cgltf_size i = 0; i < posAcc->count; ++i) assetMesh.indices[i] = (uint32_t)i;
            }
            modelAsset->meshes.push_back(std::move(assetMesh));
        }
    }
    cgltf_free(data);
    std::cout << "Successfully loaded GLTF: " << path << std::endl;
    return modelAsset;
}

std::shared_ptr<Asset> ObjLoader::load(const std::string& path) {
    auto modelAsset = std::make_shared<ModelAsset>();
    modelAsset->path = path;
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::string warn, err;

    if (!tinyobj::LoadObj(&attrib, &shapes, nullptr, &warn, &err, path.c_str())) {
        std::cerr << "TinyObjLoader: " << warn << err << std::endl;
        return nullptr;
    }

    for (const auto& shape : shapes) {
        ModelAsset::Mesh mesh;
        std::map<ModelAsset::Vertex, uint32_t> uniqueVertices{};

        for (const auto& index : shape.mesh.indices) {
            ModelAsset::Vertex vertex{};

            vertex.Position = {
                attrib.vertices[3 * index.vertex_index + 0],
                attrib.vertices[3 * index.vertex_index + 1],
                attrib.vertices[3 * index.vertex_index + 2]
            };

            if (index.normal_index >= 0) {
                vertex.Normal = {
                    attrib.normals[3 * index.normal_index + 0],
                    attrib.normals[3 * index.normal_index + 1],
                    attrib.normals[3 * index.normal_index + 2]
                };
            }

            if (index.texcoord_index >= 0) {
                vertex.TexCoords = {
                    attrib.texcoords[2 * index.texcoord_index + 0],
                    1.0f - attrib.texcoords[2 * index.texcoord_index + 1]
                };
            }

            if (uniqueVertices.count(vertex) == 0) {
                uniqueVertices[vertex] = static_cast<uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back(vertex);
            }
            mesh.indices.push_back(uniqueVertices[vertex]);
        }
        modelAsset->meshes.push_back(std::move(mesh));
    }

    std::cout << "Successfully loaded and indexed OBJ: " << path << std::endl;
    return modelAsset;
}