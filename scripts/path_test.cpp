#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <shlwapi.h>
#include <stdio.h>
#pragma comment(lib, "Shlwapi.lib")

static void test(const char* base, const char* rel)
{
    char combined[MAX_PATH];
    char full[MAX_PATH];
    BOOL isRel = PathIsRelative(rel);
    char* pc = PathCombine(combined, base, rel);
    DWORD n = GetFullPathName(pc ? combined : rel, MAX_PATH, full, NULL);
    printf("base=%s rel=%s PathIsRelative=%d PathCombine=%s GetFullPathName=%s attrs=%lu\n",
        base, rel, (int)isRel, pc ? combined : "(null)", n ? full : "(fail)",
        n ? GetFileAttributesA(full) : 0);
}

int main()
{
    char cwd[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, cwd);
    printf("cwd=%s\n", cwd);
    test("EXAMPLE_PROJECT", ".\\fonts");
    test("D:\\Projects\\bmp2image\\gui_construct\\EXAMPLE_PROJECT", ".\\fonts");
    return 0;
}