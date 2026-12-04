#pragma once

class GuProject;

BOOL GuipLoadFile(GuProject& project, LPCTSTR path);
BOOL GuipSaveFile(const GuProject& project, LPCTSTR path);