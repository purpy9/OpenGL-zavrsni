#ifndef FILE_DIALOG_H
#define FILEDIALOG_H

#include "tinyfiledialogs.h"
#include <string>

class FileDialog {
public:
	static bool getPath(std::string& path);
};

#endif