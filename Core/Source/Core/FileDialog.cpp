#include "FileDialog.h"

bool FileDialog::getPath(std::string& path) {
	const char* filters[] = {
		"*.gltf", "*.glb",
		"*.obj",
		"*.fbx",
		"*.png", "*.jpg", "*.jpeg",
		"*.wav", "*.mp3"
	};

	const char* selectedPath = tinyfd_openFileDialog(
		"Select an Asset file",
		"",
		8,
		filters,
		"All supported assets",
		0
	);

	if (selectedPath) {
		path = selectedPath;
		return true;
	}
	else {
		path.clear();
		return false;
	}
}