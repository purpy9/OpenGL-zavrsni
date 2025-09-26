#define _CRT_SECURE_NO_WARNINGS

#include "Model.h"
#include <iostream>
#include <glm.hpp>
#include <cstring>

#include <windows.h>

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

bool Model::loadFromFile(const std::wstring& path) {
	Cleanup();

	//Setting up cgltf
	cgltf_options options = {};
	cgltf_data* data = nullptr;
	cgltf_result res = {};
	
	res = cgltf_parse_file(&options, toUtf8(path).c_str(), &data);
	if (res != cgltf_result_success) {
		std::cerr << "Failed to parse glTF: " << toUtf8(path).c_str() << std::endl;
		return false;
	}

	res = cgltf_load_buffers(&options, data, toUtf8(path).c_str());
	if (res != cgltf_result_success) {
		std::cerr << "Failed to load buffers!\n";
		cgltf_free(data);
		return false;
	}

	//Iterating through the mesh
	//mi = mesh index
	//pi = primitive index
	//ai = attribute index
	for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
		cgltf_mesh* mesh = &data->meshes[mi];

		for (cgltf_size pi = 0; pi < mesh->primitives_count; ++pi) {
			cgltf_primitive* prim = &mesh->primitives[pi];

			cgltf_accessor* posAcc = nullptr;
			cgltf_accessor* normAcc = nullptr;
			cgltf_accessor* uvAcc = nullptr;

			for (cgltf_size ai = 0; ai < prim->attributes_count; ++ai) {
				cgltf_attribute* attr = &prim->attributes[ai];

				switch (attr->type) {
				case cgltf_attribute_type_position:
					posAcc = attr->data;
					break;
				case cgltf_attribute_type_normal:
					normAcc = attr->data;
					break;
				case cgltf_attribute_type_texcoord:
					uvAcc = attr->data;
					break;
				default:
					break;
				}
			}

			if (!posAcc) continue; //primitive must have positions

			std::vector<Vertex> verts;
			verts.resize(posAcc->count);

			//vi = vertex index
			for (cgltf_size vi = 0; vi < posAcc->count; ++vi) {
				float p[3] = {0.0f, 0.0f, 0.0f};
				cgltf_accessor_read_float(posAcc, vi, p, 3);
				verts[vi].Position = glm::vec3(p[0], p[1], p[2]);

				if (normAcc) {
					float n[3] = {0.0f, 0.0f, 0.0f};
					cgltf_accessor_read_float(normAcc, vi, n, 3);
					verts[vi].Normal = glm::vec3(n[0], n[1], n[2]);
				}
				else {
					verts[vi].Normal = glm::vec3(0.0f, 1.0f, 0.0f);
				}

				if (uvAcc) {
					float uv[2] = {0.0f, 0.0f};
					cgltf_accessor_read_float(uvAcc, vi, uv, 2);
					verts[vi].TexCoords = glm::vec2(uv[0], uv[1]);
				}
				else {
					verts[vi].TexCoords = glm::vec2(0.0f, 0.0f);
				}
			}

			//indices index (index index :p)
			std::vector<unsigned int> indices;

			if (prim->indices) {
				for (cgltf_size ii = 0; ii < prim->indices->count; ++ii) {
					cgltf_size idx = cgltf_accessor_read_index(prim->indices, ii);
					indices.push_back((unsigned int)idx);
				}
			}
			else {
				for (cgltf_size i = 0; i < posAcc->count; ++i) {
					indices.push_back((unsigned int)i);
				}
			}

			meshes.emplace_back(std::move(verts), std::move(indices));
		}
	}

	cgltf_free(data);
	return true;
}

void Model::Draw(const Shader& shader) const {
	for (auto& m : meshes) {
		m.Draw(shader);
	}
}

void Model::Cleanup() {
	// Clear the vector of meshes as they are no longer valid
	meshes.clear();
}

inline std::string Model::toUtf8(const std::wstring& wstr) {
	if (wstr.empty()) return {};

	int sizeNeeded = WideCharToMultiByte(
		CP_UTF8, 0, wstr.c_str(), (int)wstr.size(),
		nullptr, 0, nullptr, nullptr);

	std::string result(sizeNeeded, 0);

	WideCharToMultiByte(
		CP_UTF8, 0, wstr.c_str(), (int)wstr.size(),
		&result[0], sizeNeeded, nullptr, nullptr);

	return result;
}