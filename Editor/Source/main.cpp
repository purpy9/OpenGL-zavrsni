#include "MangoEditor.h"

int main() {
	MangoEditor* editor = new MangoEditor();

	editor->Run();

	delete editor;
	
	return 0;
}