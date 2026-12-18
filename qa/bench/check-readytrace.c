/* Probe only the current token's access to a new, private-named realtime
   kernel ReadyThread trace. No ETL file is opened or retained. */
#include <windows.h>
#include <evntrace.h>
#include <objbase.h>
#include <stdio.h>
int main(int argc,char **argv) {
    struct {EVENT_TRACE_PROPERTIES properties; WCHAR name[96];} p={0};
    WCHAR name[96]; TRACEHANDLE trace=0;
    swprintf(name,96,L"LaTaqnatReadyCheck-%lu",GetCurrentProcessId());
    p.properties.Wnode.BufferSize=sizeof(p);
    p.properties.Wnode.Flags=WNODE_FLAG_TRACED_GUID;
    p.properties.Wnode.ClientContext=1;
    if(FAILED(CoCreateGuid(&p.properties.Wnode.Guid))) return 2;
    p.properties.LogFileMode=EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_SYSTEM_LOGGER_MODE;
    BOOL network=argc==2 && !strcmp(argv[1],"network");
    p.properties.EnableFlags=network?EVENT_TRACE_FLAG_NETWORK_TCPIP:EVENT_TRACE_FLAG_DISPATCHER;
    p.properties.LoggerNameOffset=sizeof(EVENT_TRACE_PROPERTIES);
    ULONG status=StartTraceW(&trace,name,&p.properties);
    printf("StartTrace(%s) Win32=%lu\n",network?"TCP/IP":"ReadyThread",status);
    if(status==ERROR_SUCCESS){
        ULONG stopped=ControlTraceW(trace,name,&p.properties,EVENT_TRACE_CONTROL_STOP);
        printf("StopTrace Win32=%lu\n",stopped); return stopped==0?0:2;
    }
    return status==ERROR_ACCESS_DENIED || status==ERROR_PRIVILEGE_NOT_HELD?1:2;
}
