#pragma once
#include <shellapi.h>
#include <shlobj.h>
#include "link.h"
inline bool installed(){
    HKEY key;
    if(RegOpenKeyEx(HKEY_LOCAL_MACHINE,L"SOFTWARE\\ASIO\\PC FFT",0,KEY_READ,&key))return false;
    RegCloseKey(key);return true;
}
inline bool configure(bool remove){
    wchar_t folder[MAX_PATH],id[40];
    if(FAILED(SHGetFolderPath(nullptr,CSIDL_PROGRAM_FILES,nullptr,0,folder)))return false;
    StringFromGUID2(pcid,id,40);
    std::wstring dir=std::wstring(folder)+L"\\PC FFT", path=dir+L"\\PCFFT-ASIO.dll";
    std::wstring cls=std::wstring(L"SOFTWARE\\Classes\\CLSID\\")+id;
    const wchar_t* name=L"SOFTWARE\\ASIO\\PC FFT";
    if(remove){
        if(!DeleteFile(path.c_str())&&GetLastError()!=ERROR_FILE_NOT_FOUND&&GetLastError()!=ERROR_PATH_NOT_FOUND)return false;
        auto del=[](const wchar_t* k){auto r=RegDeleteTree(HKEY_LOCAL_MACHINE,k);return r==0||r==ERROR_FILE_NOT_FOUND;};
        if(!del(name)||!del(cls.c_str()))return false;
        RemoveDirectory(dir.c_str());return true;
    }
    HRSRC res=FindResource(nullptr,MAKEINTRESOURCE(101),RT_RCDATA);
    auto bytes=SizeofResource(nullptr,res);
    auto data=LockResource(LoadResource(nullptr,res));
    if(!bytes||!data)return false;
    if(!CreateDirectory(dir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    if(GetFileAttributes(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return false;
    HANDLE file=CreateFile(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD size=0;bool ok=WriteFile(file,data,bytes,&size,nullptr)&&size==bytes;
    CloseHandle(file);
    auto set=[](std::wstring k,const wchar_t* key,const wchar_t* val){
        return !RegSetKeyValue(HKEY_LOCAL_MACHINE,k.c_str(),key,REG_SZ,val,DWORD((wcslen(val)+1)*2));
    };
    auto server=cls+L"\\InprocServer32";
    if(ok&&set(server,nullptr,path.c_str())&&set(server,L"ThreadingModel",L"Both")
       &&set(name,L"CLSID",id)&&set(name,L"Description",L"PC FFT"))return true;
    configure(true);return false;
}
inline void setup(HWND parent){
    wchar_t exe[MAX_PATH];GetModuleFileName(nullptr,exe,MAX_PATH);
    bool remove=installed();
    if(MessageBox(parent,remove?L"Retirer le pilote PC FFT du système ? Ferme Arena avant de continuer.":
       L"Enregistrer le pilote ASIO x64 dans Windows ? Ferme Arena avant de continuer. Relance ensuite Arena et choisis PC FFT dans Audio.",
       L"PC FFT",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
    SHELLEXECUTEINFO info{sizeof(info)};
    info.hwnd=parent;info.lpVerb=L"runas";info.lpFile=exe;info.lpParameters=remove?L"--remove":L"--install";
    info.nShow=SW_NORMAL;info.fMask=SEE_MASK_NOCLOSEPROCESS;
    if(!ShellExecuteEx(&info))return;
    WaitForSingleObject(info.hProcess,INFINITE);
    DWORD code=1;GetExitCodeProcess(info.hProcess,&code);CloseHandle(info.hProcess);
    MessageBox(parent,code?L"Échec. Ferme les logiciels audio et vérifie les droits administrateur.":
        remove?L"Pilote retiré.":L"Pilote enregistré. Relance Arena et sélectionne PC FFT.",L"PC FFT",MB_OK);
}

