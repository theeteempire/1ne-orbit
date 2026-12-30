#pragma once
#include "file_browser.h"
#include "zip.h"
int fb_extract(const FileBrowser*,const char*,size_t,const char*,char*,size_t,ZipProgress,void*);
