#include "gallery.hpp"
#include <iostream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main(int argc,char** argv) try {
#ifdef _WIN32
    DWORD pid;
    if(argc==1 && GetConsoleProcessList(&pid,1)==1) FreeConsole();
#endif
    return gallery::launch(argc,argv);
} catch(const std::exception& e) {
    std::cerr<<"Pixelux Gallery: "<<e.what()<<'\n';
#ifdef _WIN32
    if(argc==1) MessageBoxA(nullptr,e.what(),"Pixelux Gallery",MB_ICONERROR);
#endif
    return 1;
}
