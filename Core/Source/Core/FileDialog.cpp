#include "FileDialog.h"

bool FileDialog::getPath(std::string& path) {
    const char* filters[] = {
        "*.gltf", "*.glb", "*.obj", "*.fbx",
        "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.tga",
        "*.wav", "*.mp3", "*.ogg"
    };
    int numFilters = sizeof(filters) / sizeof(filters[0]);

    // FIX: Passing NULL instead of "assets/" stops Windows from glitching 
    // the File Name box, and allows you to select files normally!
    const char* selectedPath = tinyfd_openFileDialog(
        "Select an Asset file",
        NULL,
        numFilters,
        filters,
        "All supported assets",
        0
    );

    if (selectedPath) {
        path = selectedPath;
        return true;
    }

    path.clear();
    return false;
}