#include <windows.h>
#include <stdio.h>
static HANDLE rd, proc;
void VideoClose(void){ if(proc){TerminateProcess(proc,0);CloseHandle(proc);CloseHandle(rd);proc=0;} }
int VideoOpen(const char *ff,const char *file,double start){
  SECURITY_ATTRIBUTES sa={sizeof sa,0,TRUE}; HANDLE wr; VideoClose();
  if(!CreatePipe(&rd,&wr,&sa,1<<22)) return 0;
  SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0);
  char c[2400]; snprintf(c,sizeof c,"\"%s\" -v quiet -ss %.3f -i \"%s\" -an -vf scale=640:360:force_original_aspect_ratio=decrease,pad=640:360:-1:-1,fps=30 -f rawvideo -pix_fmt rgba -",ff,start,file);
  wchar_t w[2400]; MultiByteToWideChar(CP_UTF8,0,c,-1,w,2400);
  STARTUPINFOW si={sizeof si}; si.dwFlags=STARTF_USESTDHANDLES; si.hStdOutput=wr; PROCESS_INFORMATION pi;
  BOOL ok=CreateProcessW(0,w,0,0,TRUE,CREATE_NO_WINDOW,0,0,&si,&pi); CloseHandle(wr);
  if(!ok){CloseHandle(rd);return 0;} CloseHandle(pi.hThread); proc=pi.hProcess; return 1;
}
int VideoRead(unsigned char *buf,int size){
  DWORD av=0,n; if(!proc||!PeekNamedPipe(rd,0,0,0,&av,0)||av<(DWORD)size) return 0;
  for(int got=0;got<size;got+=n) if(!ReadFile(rd,buf+got,size-got,&n,0)||!n) return 0;
  return 1;
}
