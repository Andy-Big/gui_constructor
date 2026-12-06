// Standalone test: MSVC + MFC-less copy of parse logic
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <stdio.h>
#include <tchar.h>

int main()
{
    const TCHAR* dir = _T("D:\\Projects\\bmp2image\\gui_construct\\EXAMPLE_PROJECT\\fonts");
    TCHAR pattern[MAX_PATH];
    _stprintf_s(pattern, _T("%s\\fnt*.*"), dir);
    TCHAR header[MAX_PATH];
    _stprintf_s(header, _T("%s\\lcd_ui_fonts.h"), dir);
    printf("dir attr %lu\n", GetFileAttributes(dir));
    printf("header attr %lu\n", GetFileAttributes(header));
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(pattern, &fd);
    int n = 0;
    if (h == INVALID_HANDLE_VALUE)
        printf("FindFirst failed %lu\n", GetLastError());
    else
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                printf("  %S\n", fd.cFileName);
                n++;
            }
        } while (FindNextFile(h, &fd));
        FindClose(h);
    }
    printf("count %d\n", n);
    return 0;
}