#include "FileDialog.h"

bool FileDialog::getPath(std::string& path) {
    const char* filters[] = { "*.glb", "*.gltf" };

    const char* selectedPath = tinyfd_openFileDialog(
        "Select a GLTF/GLB file",
        "",
        2,
        filters,
        "GLTF/GLB files",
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
