#include <winsock2.h>
#include <ws2tcpip.h>
#include "manager.h"
#include "command.h"
#include "microphone_client.h"
#include "../../camera/camera_ids.h"
#include "device_profile.h"
#include <mfapi.h>
#include <mfidl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct NativeManager {
    HWND window;HANDLE thread,tracker_thread,wake,cancel,quit_event;CRITICAL_SECTION lock;
    volatile LONG quit,stop,cancel_op,epoch,adb_protocol_atomic,tracker_connected,discover_needed,cancelled_qr_session;volatile LONG64 revision;
    uint32_t active_qr_session;
    NativeCommand queue[8];int count;NativeView view,shared;
    Process capture,host;AwmHub hub;Device selected;NativeCaptureProfile profile;wchar_t directory[AWM_PATH],settings_path[AWM_PATH];
    int adb_protocol;ULONGLONG discover_at,outputs_at,start_at,retry_at,unlive_since;unsigned retries,discover_failures;bool desired,injected,muted;
    long zoom_milli,pan_x_milli,pan_y_milli;
    char last_guard_error[2048];
};
static void sync_busy(NativeManager *m){
    m->view.busy=m->view.op_probe||m->view.op_pair_connect||m->view.op_deps||m->view.op_install||m->view.phase==N_STARTING;
}
static bool scrcpy_version_ok(const char *v){
    if(!v)return false;
    const char *p=strstr(v,"scrcpy ");if(!p)return false;
    int maj=0,min=0,pat=0;
    if(sscanf(p+7,"%d.%d.%d",&maj,&min,&pat)<2)return false;
    return maj>5||(maj==5&&(min>0||pat>=1));
}
static void publish(NativeManager *m){sync_busy(m);EnterCriticalSection(&m->lock);m->shared=m->view;InterlockedIncrement64(&m->revision);LeaveCriticalSection(&m->lock);if(m->window)PostMessageW(m->window,NATIVE_UPDATE,0,0);}
static void log_text(NativeManager *m,const char *t){char clean[8192];awm_copy(clean,sizeof(clean),t);redact_text(clean,&m->view.devices);size_t n=strlen(m->view.diagnostics),l=strlen(clean);if(n+l+3>=AWM_TEXT){memmove(m->view.diagnostics,m->view.diagnostics+n/2,n-n/2+1);n=strlen(m->view.diagnostics);m->view.log_generation++;}snprintf(m->view.diagnostics+n,AWM_TEXT-n,"%s\r\n",clean);m->view.log_entries++;}
static void notice(NativeManager *m,const char *t){awm_copy(m->view.notice,sizeof(m->view.notice),t);log_text(m,t);publish(m);}
static void save_settings(NativeManager *m){m->view.profile_saved=m->view.settings_writable&&native_settings_save(&m->view.settings,m->settings_path);if(m->view.profile_saved)m->view.persisted_settings=m->view.settings;else awm_copy(m->view.notice,sizeof(m->view.notice),"Settings were not saved; the existing rejected/unwritable file is preserved.");}
static void path(NativeManager *m,wchar_t *p,const wchar_t *name){swprintf(p,AWM_PATH,L"%s\\%s",m->directory,name);}
static bool run_quiet(NativeManager *m,Arguments *a,const char *input,char *out,size_t cap,DWORD timeout,bool quiet){
    char err[2048]={0};DWORD code=0;bool ok=process_run(a,m->view.settings.adb,input,m->cancel,timeout,out,cap,&code,err,sizeof(err));
    if(!ok||code){if(quiet||m->stop||WaitForSingleObject(m->cancel,0)==WAIT_OBJECT_0)return false;if(input)notice(m,"Pairing failed or cancelled; the pairing code was not logged.");else notice(m,err[0]?err:out);return false;}return true;
}
static bool run(NativeManager *m,Arguments *a,const char *input,char *out,size_t cap,DWORD timeout){return run_quiet(m,a,input,out,cap,timeout,false);}
static bool guard_checked(NativeManager *m,bool quiet_repeat){
    char err[2048]={0};
    if(!m->adb_protocol)awm_copy(err,sizeof(err),"ADB is unverified. Choose its executable in Setup.");
    else if(!adb_server_compatible(m->adb_protocol,err,sizeof(err))){}
    else{m->last_guard_error[0]=0;return true;}
    if(!quiet_repeat||strcmp(m->last_guard_error,err)){awm_copy(m->last_guard_error,sizeof(m->last_guard_error),err);notice(m,err);}
    return false;
}
static bool guard(NativeManager *m){return guard_checked(m,false);}
static void adb_args(NativeManager *m,Arguments *a,const Device *d){memset(a,0,sizeof(*a));args_add(a,m->view.settings.adb);if(d){wchar_t id[256];if(d->transport_id[0]){args_add(a,L"-t");utf8_to_wide(d->transport_id,id,256);}else{args_add(a,L"-s");utf8_to_wide(d->serial,id,256);}args_add(a,id);}}
static void stop(NativeManager *m,const char *why,bool failed){
    /* Signal media_host's stop_event first and close media_host before capture
       so the export pipe breaks immediately and scrcpy-awm exits cleanly without
       waiting for the fallback TerminateProcess timeout. */
    if(m->hub.view)awm_hub_stop(&m->hub);process_close(&m->host);process_close(&m->capture);
    AwmHub closing;EnterCriticalSection(&m->lock);closing=m->hub;memset(&m->hub,0,sizeof(m->hub));LeaveCriticalSection(&m->lock);
    awm_hub_close(&closing);
    m->unlive_since=0;m->discover_failures=0;m->view.op_session=false;
    m->view.active=false;m->view.source_live=m->view.microphone_forwarding=false;m->view.phase=failed?N_ERROR:N_IDLE;m->view.mapping_name[0]=0;m->view.peak=0;m->view.active_serial[0]=m->view.active_transport[0]=0;m->view.request_width=m->view.request_height=m->view.request_format=0;m->view.camera_requests=m->view.repeated_samples=0;m->view.decode_hw=0;m->view.active_camera_clients=0;m->view.decode_us_mean=m->view.convert_us_mean=m->view.decode_us_last=m->view.convert_us_last=m->view.playout_delay_us=0;
    awm_copy(m->view.camera_status,512,why);awm_copy(m->view.mic_status,512,"Phone microphone stopped; driver queue resets on producer close.");
    if(failed&&m->desired&&m->profile.reconnect&&m->retries<3){m->retry_at=GetTickCount64()+3000;m->retries++;m->view.phase=N_RECONNECTING;}else{m->desired=false;m->retry_at=0;}notice(m,why);
}
static void outputs(NativeManager *m){
    IMFAttributes *a=NULL;IMFActivate **devices=NULL;UINT32 count=0;m->view.camera_registered=false;m->view.camera_name[0]=0;
    if(SUCCEEDED(MFCreateAttributes(&a,1))&&SUCCEEDED(IMFAttributes_SetGUID(a,&MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,&MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID))&&SUCCEEDED(MFEnumDeviceSources(a,&devices,&count))){
        for(UINT32 i=0;i<count;i++){wchar_t *name=NULL;UINT32 len=0;if(SUCCEEDED(IMFActivate_GetAllocatedString(devices[i],&MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME,&name,&len))){if(wcsstr(name,AWM_CAMERA_FRIENDLY)){m->view.camera_registered=true;awm_wcopy(m->view.camera_name,256,name);}CoTaskMemFree(name);}IMFActivate_Release(devices[i]);}CoTaskMemFree(devices);}if(a)IMFAttributes_Release(a);
    m->view.microphone_installed=false;m->view.microphone_name[0]=0;m->view.microphone_id[0]=0;
    HANDLE h=CreateFileW(L"\\\\.\\AWMPhoneMic",0,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
    if(h!=INVALID_HANDLE_VALUE){
        CloseHandle(h);AudioEndpoints *endpoints=calloc(1,sizeof(*endpoints));char err[512];
        if(endpoints&&audio_enumerate(endpoints,err,sizeof(err))){int matches=0;for(int i=0;i<endpoints->count;i++){AudioEndpoint *ep=&endpoints->items[i];if(ep->flow==eCapture&&ep->state==DEVICE_STATE_ACTIVE&&wcsstr(ep->name,L"Android Webcam Microphone")){matches++;awm_wcopy(m->view.microphone_name,256,ep->name);awm_wcopy(m->view.microphone_id,1024,ep->id);}}m->view.microphone_installed=matches==1;}
        free(endpoints);
    }
    awm_copy(m->view.output_status,512,m->view.camera_registered?"Camera is enumerated by Windows; receiver delivery is a separate test.":"Camera is not registered. Use Setup → Install camera source / Register camera.");
    m->view.outputs_checked=true;
    m->outputs_at=GetTickCount64()+(m->view.active&&!m->profile.audio&&m->view.camera_registered?30000:5000);
}
static void tools(NativeManager *m){
    Arguments *a=calloc(1,sizeof(*a));char *out=calloc(AWM_TEXT,1),*help=calloc(AWM_TEXT,1),*ah=calloc(AWM_TEXT,1);if(!a||!out||!help||!ah)goto done;
    m->view.op_deps=true;publish(m);m->adb_protocol=0;m->view.adb_protocol=0;InterlockedExchange(&m->adb_protocol_atomic,0);args_add(a,m->view.settings.adb);args_add(a,L"version");
    if(run(m,a,NULL,out,AWM_TEXT,5000)){int x,y;sscanf(out,"Android Debug Bridge version %d.%d.%d",&x,&y,&m->adb_protocol);m->view.adb_protocol=m->adb_protocol;InterlockedExchange(&m->adb_protocol_atomic,m->adb_protocol);out[strcspn(out,"\r\n")]=0;awm_copy(m->view.adb_version,256,out);a->count=1;args_add(a,L"help");run(m,a,NULL,ah,AWM_TEXT,5000);}
    a->count=0;args_add(a,m->view.settings.scrcpy);args_add(a,L"--version");
    if(run(m,a,NULL,out,AWM_TEXT,5000)){out[strcspn(out,"\r\n")]=0;awm_copy(m->view.scrcpy_version,256,out);a->count=1;args_add(a,L"--help");run(m,a,NULL,help,AWM_TEXT,5000);}
    parse_features(help,ah,&m->view.features);path(m,m->view.capture_client,L"scrcpy-awm.exe");a->count=0;args_add(a,m->view.capture_client);args_add(a,L"--version");m->view.capture_version[0]=0;if(run(m,a,NULL,out,AWM_TEXT,5000)){out[strcspn(out,"\r\n")]=0;awm_copy(m->view.capture_version,256,out);}outputs(m);
done:free(a);free(out);free(help);free(ah);m->view.op_deps=false;publish(m);
}
static bool sock_read_exact(SOCKET s,char *buf,int len,volatile LONG *quit){
    int got=0;
    while(got<len&&!*quit){
        fd_set rd;FD_ZERO(&rd);FD_SET(s,&rd);struct timeval tv={0,250000};
        int ready=select(0,&rd,NULL,NULL,&tv);
        if(ready<0)return false;
        if(ready==0)continue;
        int n=recv(s,buf+got,len-got,0);
        if(n<=0)return false;
        got+=n;
    }
    return got==len&&!*quit;
}
static DWORD WINAPI adb_tracker_proc(void *context){
    /* Event-driven ADB device watcher via loopback host:track-devices-l.
       Never spawns or restarts the shared ADB server; only connects when the
       verified local server on port 5037 matches the selected ADB protocol. */
    NativeManager *m=context;
    while(!m->quit){
        int proto=(int)InterlockedCompareExchange(&m->adb_protocol_atomic,0,0);
        wchar_t override_buf[32];
        if(!proto||GetEnvironmentVariableW(L"ADB_SERVER_SOCKET",override_buf,32)||GetEnvironmentVariableW(L"ANDROID_ADB_SERVER_PORT",override_buf,32)){
            WaitForSingleObject(m->quit_event,1000);continue;
        }
        char err[256];
        if(!adb_server_compatible(proto,err,sizeof(err))){WaitForSingleObject(m->quit_event,3000);continue;}
        SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(s==INVALID_SOCKET){WaitForSingleObject(m->quit_event,2000);continue;}
        DWORD ms=1000;setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(const char *)&ms,sizeof(ms));
        struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(5037);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        if(connect(s,(struct sockaddr *)&a,sizeof(a))==SOCKET_ERROR){closesocket(s);WaitForSingleObject(m->quit_event,2000);continue;}
        const char req[]="0014host:track-devices-l";
        char okay[4]={0};
        if(send(s,req,(int)sizeof(req)-1,0)!=(int)sizeof(req)-1||!sock_read_exact(s,okay,4,&m->quit)||memcmp(okay,"OKAY",4)){
            closesocket(s);WaitForSingleObject(m->quit_event,2000);continue;
        }
        InterlockedExchange(&m->tracker_connected,1);
        while(!m->quit){
            char hex[5]={0};if(!sock_read_exact(s,hex,4,&m->quit))break;
            char *end=NULL;long payload=strtol(hex,&end,16);if(end!=hex+4||payload<0||payload>262144)break;
            bool ok=true;char drain[2048];
            while(payload>0&&ok){int chunk=payload>(long)sizeof(drain)?(int)sizeof(drain):(int)payload;ok=sock_read_exact(s,drain,chunk,&m->quit);payload-=chunk;}
            if(!ok)break;
            InterlockedExchange(&m->discover_needed,1);SetEvent(m->wake);
        }
        InterlockedExchange(&m->tracker_connected,0);closesocket(s);
        if(!m->quit)WaitForSingleObject(m->quit_event,2000);
    }
    return 0;
}
static void discover(NativeManager *m,bool periodic){
    m->discover_at=GetTickCount64()+(InterlockedCompareExchange(&m->tracker_connected,0,0)?15000:3000);
    if(!guard_checked(m,periodic))return;Arguments *a=calloc(1,sizeof(*a));DeviceList *list=calloc(1,sizeof(*list));char *out=calloc(AWM_TEXT,1);if(!a||!list||!out)goto done;
    adb_args(m,a,NULL);args_add(a,L"devices");args_add(a,L"-l");
    if(!run_quiet(m,a,NULL,out,AWM_TEXT,3000,periodic&&m->view.active&&m->view.source_live&&m->discover_failures==0)||!parse_adb_devices(out,list)){
        if(!m->stop&&WaitForSingleObject(m->cancel,0)!=WAIT_OBJECT_0&&m->view.active){
            /* Tolerate one transient adb-devices timeout while video frames are
               actively arriving; stop immediately on a second failure or unlive stream. */
            if(periodic&&m->view.source_live&&++m->discover_failures<2){m->discover_at=GetTickCount64()+1500;log_text(m,"Transient ADB discovery timeout during live stream; retrying before stopping.");goto done;}
            stop(m,"ADB discovery failed; phone outputs stopped.",true);
        }
        goto done;
    }
    m->discover_failures=0;
    for(int i=0;i<list->count;i++){Device *d=&list->items[i];int old=find_device(&m->view.devices,d->serial,d->transport_id);if(d->state==DEV_AUTHORIZED){if(old>=0&&m->view.devices.items[old].sdk){d->sdk=m->view.devices.items[old].sdk;awm_copy(d->android,64,m->view.devices.items[old].android);}else{adb_args(m,a,d);args_add(a,L"shell");args_add(a,L"getprop");args_add(a,L"ro.build.version.sdk");if(run(m,a,NULL,out,AWM_TEXT,1500))d->sdk=atoi(out);a->count--;args_add(a,L"ro.build.version.release");if(run(m,a,NULL,out,AWM_TEXT,1500)){out[strcspn(out,"\r\n")]=0;awm_copy(d->android,64,out);}}}}
    merge_devices(&m->view.devices,list);if(m->view.active){int i=find_device(list,m->selected.serial,m->selected.transport_id);if(i<0||list->items[i].state!=DEV_AUTHORIZED)stop(m,"Selected phone disconnected or lost authorization.",true);}publish(m);
done:free(a);free(list);free(out);
}
static bool selected(NativeManager *m,Device *d){int i=find_device(&m->view.devices,d->serial,d->transport_id);if(i<0||m->view.devices.items[i].state!=DEV_AUTHORIZED){notice(m,"The selected transport is unavailable. Refresh and select it again.");return false;}*d=m->view.devices.items[i];return true;}
static bool capabilities_ready(const NativeManager *m,const Device *d,CaptureKind kind){
    if(!m->view.capabilities_serial[0]||strcmp(m->view.capabilities_serial,d->serial)||strcmp(m->view.capabilities_transport,d->transport_id)||strcmp(m->view.capabilities_version,m->view.scrcpy_version))return false;
    return kind==CAPTURE_CAMERA?m->view.capabilities_camera_ok:m->view.capabilities_screen_ok;
}
static void probe(NativeManager *m,Device d,CaptureKind kind){
    m->view.probe_revision++;
    if(m->view.active||!selected(m,&d)||!guard(m)){publish(m);return;}
    if(kind==CAPTURE_CAMERA&&(d.sdk<31||d.transport==TRANSPORT_EMULATOR)){notice(m,"This transport supports screen probing; camera mode needs a physical Android 12+ phone.");return;}
    Arguments *a=calloc(1,sizeof(*a));char *out=calloc(AWM_TEXT,1);if(!a||!out)goto done;
    m->view.op_probe=true;m->view.capabilities_serial[0]=0;m->view.capabilities_camera_ok=false;m->view.capabilities_screen_ok=false;publish(m);
    memset(&m->view.capabilities,0,sizeof(m->view.capabilities));memset(&m->view.displays,0,sizeof(m->view.displays));
    bool can_camera=d.sdk>=31&&d.transport!=TRANSPORT_EMULATOR;
    wchar_t serial[256],server[AWM_PATH];path(m,server,L"scrcpy-server-awm");bool pixel=can_camera&&native_pixel_profile(&d)&&path_is_file(server);
    utf8_to_wide(d.serial,serial,256);args_add(a,pixel?m->view.capture_client:m->view.settings.scrcpy);args_add(a,L"--serial");args_add(a,serial);
    if(can_camera)args_add(a,L"--list-camera-sizes");
    args_add(a,L"--list-displays");args_add(a,L"--list-encoders");
    if(run(m,a,NULL,out,AWM_TEXT,15000)){
        parse_capabilities(out,&m->view.capabilities);native_parse_displays(out,&m->view.displays);log_text(m,out);
        m->view.capabilities_camera_ok=can_camera&&m->view.capabilities.camera_count>0;
        m->view.capabilities_screen_ok=m->view.displays.count>0;
        bool recognized=kind==CAPTURE_CAMERA?m->view.capabilities_camera_ok:m->view.capabilities_screen_ok;
        if(recognized||m->view.capabilities_camera_ok||m->view.capabilities_screen_ok){
            awm_copy(m->view.capabilities_serial,256,d.serial);awm_copy(m->view.capabilities_transport,32,d.transport_id);
            awm_copy(m->view.capabilities_version,256,m->view.scrcpy_version);m->view.capabilities_kind=kind;
        }
        if(recognized)notice(m,"Ready to start.");
        else notice(m,"No recognized usable source enumeration. Inspect diagnostics; unknown output is not healthy.");
    }
done:free(a);free(out);m->view.op_probe=false;publish(m);
}
static void start(NativeManager *m,Device d,NativeCaptureProfile p,LONG epoch){
    if(m->view.active||!selected(m,&d)||!guard(m))return;
    if(!capabilities_ready(m,&d,p.kind)){notice(m,"Inspect this source on the selected transport before starting.");m->desired=false;return;}
    char err[2048]={0},note[1024];if(!native_capture_declared(&p,&m->view.capabilities,&m->view.displays,note,sizeof(note))){notice(m,note);m->desired=false;return;}
    if(p.audio&&!m->view.microphone_installed){notice(m,"Phone microphone output unavailable: our signed driver is not installed. Choose Audio Off explicitly for video-only capture.");m->desired=false;return;}
    if(!scrcpy_version_ok(m->view.scrcpy_version)||!strstr(m->view.capture_version,"AWM export protocol 3")){notice(m,"A compatible upstream scrcpy 5.0.1+ probe client and AWM export protocol 3 client are required.");m->desired=false;return;}
    GUID guid;CoCreateGuid(&guid);wchar_t id[64],pipe[200],exe[AWM_PATH],b[128];StringFromGUID2(&guid,id,64);swprintf(pipe,200,L"\\\\.\\pipe\\AWM.Export.%s",id);swprintf(m->view.mapping_name,200,L"Local\\AWM.Camera.Frames.%s",id);
    Arguments *a=calloc(1,sizeof(*a)),*ha=calloc(1,sizeof(*ha));if(!a||!ha){free(a);free(ha);m->desired=false;return;}
    path(m,exe,L"scrcpy-awm.exe");if(!native_capture_args_profile(exe,pipe,&d,&p,&m->view.features,a,err,sizeof(err))){notice(m,err);free(a);free(ha);m->desired=false;return;}
    quote_windows_args(a,m->view.command,32768);path(m,exe,L"awm-media-host.exe");args_add(ha,exe);args_add(ha,L"--pipe");args_add(ha,pipe);args_add(ha,L"--mapping");args_add(ha,m->view.mapping_name);
    args_add(ha,L"--scaler");swprintf(b,128,L"%u",m->view.settings.pipeline_scaler);args_add(ha,b);args_add(ha,L"--framing");swprintf(b,128,L"%u",p.framing);args_add(ha,b);
    args_add(ha,L"--video-buffer");swprintf(b,128,L"%u",m->view.settings.video_buffer);args_add(ha,b);args_add(ha,L"--capture-fps");swprintf(b,128,L"%d",p.kind==CAPTURE_CAMERA?p.camera.fps:p.screen.fps_limit);args_add(ha,b);
    args_add(ha,L"--rotate");swprintf(b,128,L"%d",p.rotation);args_add(ha,b);if(p.kind==CAPTURE_SCREEN)args_add(ha,L"--screen");if(p.mirror)args_add(ha,L"--mirror");if(p.audio)args_add(ha,L"--microphone");
    m->view.op_session=true;m->view.phase=N_STARTING;publish(m);
    bool ok=epoch==m->epoch&&WaitForSingleObject(m->cancel,0)!=WAIT_OBJECT_0&&process_start(&m->host,ha,m->view.settings.adb,NULL,true,err,sizeof(err));free(ha);
    if(ok){ULONGLONG deadline=GetTickCount64()+3000;AwmHub opened={0};while(!awm_hub_open_named(&opened,false,m->view.mapping_name)&&GetTickCount64()<deadline&&WaitForSingleObject(m->cancel,40)==WAIT_TIMEOUT&&process_alive(&m->host)){}
        EnterCriticalSection(&m->lock);m->hub=opened;
        if(m->hub.view){
            InterlockedExchange(&m->hub.view->live_zoom_milli,m->zoom_milli);
            InterlockedExchange(&m->hub.view->live_pan_x_milli,m->pan_x_milli);
            InterlockedExchange(&m->hub.view->live_pan_y_milli,m->pan_y_milli);
            InterlockedExchange(&m->hub.view->muted,m->muted?1:0);
        }
        LeaveCriticalSection(&m->lock);
        ok=m->hub.view!=NULL&&WaitForSingleObject(m->cancel,0)!=WAIT_OBJECT_0;}
    if(ok)ok=process_start(&m->capture,a,m->view.settings.adb,NULL,true,err,sizeof(err));free(a);
    if(!ok||epoch!=m->epoch||WaitForSingleObject(m->cancel,0)==WAIT_OBJECT_0){stop(m,err[0]?err:"Start cancelled or media host did not become ready.",false);return;}
    m->selected=d;m->profile=p;m->view.active_profile=p;m->start_at=GetTickCount64();m->unlive_since=0;m->discover_failures=0;m->view.active=true;m->view.active_kind=p.kind;m->view.receiver_checked=false;m->view.frames=m->view.audio_samples=0;
    awm_copy(m->view.active_serial,256,d.serial);awm_copy(m->view.active_transport,32,d.transport_id);native_capture_set(&m->view.settings,d.serial,&p);save_settings(m);
    notice(m,p.kind==CAPTURE_SCREEN?"Starting selected phone display.":"Starting selected phone camera.");publish(m);
}
static bool validate_paths(NativeManager *m,const NativeSettings *candidate){
    if(!path_is_file(candidate->adb)||!path_is_file(candidate->scrcpy)){notice(m,"Both selected executable paths must exist; previous paths were preserved.");return false;}
    Arguments *a=calloc(1,sizeof(*a));char *out=calloc(AWM_TEXT,1);if(!a||!out){free(a);free(out);return false;}
    char error[1024];DWORD code=0;args_add(a,candidate->adb);args_add(a,L"version");
    bool ok=process_run(a,candidate->adb,NULL,m->cancel,5000,out,AWM_TEXT,&code,error,sizeof(error))&&code==0&&strstr(out,"Android Debug Bridge version ");
    if(ok){a->count=0;args_add(a,candidate->scrcpy);args_add(a,L"--version");ok=process_run(a,candidate->adb,NULL,m->cancel,5000,out,AWM_TEXT,&code,error,sizeof(error))&&code==0&&scrcpy_version_ok(out);}
    free(a);free(out);if(!ok)notice(m,"Executable validation failed. Select ADB and a compatible upstream scrcpy 5.0.1+; previous paths were preserved.");return ok;
}
static void parse_mdns(const char *raw,MdnsList *list){
    memset(list,0,sizeof(*list));
    for(const char *p=raw;*p;){
        const char *e=strchr(p,'\n');size_t len=e?(size_t)(e-p):strlen(p);char line[512];
        if(len>=sizeof(line))len=sizeof(line)-1;memcpy(line,p,len);line[len]=0;
        char svc[128]={0},type[128]={0},addr[128]={0};
        if(sscanf(line,"%127s %127s %127s",svc,type,addr)==3&&strstr(type,"_adb-tls-")&&strchr(addr,':')){
            bool pairing=strstr(type,"pairing")!=NULL;bool dup=false;
            for(int i=0;i<list->count;i++)if(!strcmp(list->items[i].address,addr)&&list->items[i].pairing==pairing)dup=true;
            if(!dup&&list->count<AWM_MDNS_MAX){
                MdnsService *item=&list->items[list->count++];
                awm_copy(item->name,sizeof(item->name),svc);awm_copy(item->address,sizeof(item->address),addr);item->pairing=pairing;
            }
        }
        if(!e)break;p=e+1;
    }
}
static void mdns_host_of(const char *addr,char *host,size_t cap){
    const char *c=strrchr(addr,':');size_t n=c?(size_t)(c-addr):strlen(addr);
    if(n>=cap)n=cap-1;memcpy(host,addr,n);host[n]=0;
}
static void mdns_instance_stem(const char *svc,char *stem,size_t cap){
    /* Android wireless ADB names follow `adb-<serial>-<rand>` (or `studio-<id>`).
       Extract the `adb-<serial>` identity stem for strict service correlation (Issue #4). */
    awm_copy(stem,cap,svc);
    if(!strncmp(stem,"adb-",4)){
        char *second=strchr(stem+4,'-');
        if(second)*second=0;
    }
}
static void correlate_mdns(const MdnsList *list,const DeviceList *devices,MdnsPhone *phones,int *phone_count){
    int count=0;memset(phones,0,sizeof(MdnsPhone)*AWM_MDNS_MAX);
    /* First pass: collect unique phones by strict mDNS service instance stem. */
    for(int i=0;i<list->count;i++){
        const MdnsService *s=&list->items[i];
        char stem[128],host[128];mdns_instance_stem(s->name,stem,sizeof(stem));mdns_host_of(s->address,host,sizeof(host));
        int idx=-1;
        for(int k=0;k<count;k++)if(!strcmp(phones[k].instance_id,stem)){idx=k;break;}
        if(idx<0){
            if(count>=AWM_MDNS_MAX)continue;
            idx=count++;
            awm_copy(phones[idx].name,sizeof(phones[idx].name),s->name);
            awm_copy(phones[idx].instance_id,sizeof(phones[idx].instance_id),stem);
            awm_copy(phones[idx].host,sizeof(phones[idx].host),host);
        }
        if(s->pairing){
            if(!phones[idx].has_pair){awm_copy(phones[idx].pair_address,sizeof(phones[idx].pair_address),s->address);phones[idx].has_pair=true;}
        }else{
            if(!phones[idx].has_connect){awm_copy(phones[idx].connect_address,sizeof(phones[idx].connect_address),s->address);phones[idx].has_connect=true;awm_copy(phones[idx].name,sizeof(phones[idx].name),s->name);}
            else if(strcmp(phones[idx].connect_address,s->address)!=0){phones[idx].connect_ambiguous=true;}
        }
    }
    /* Second pass: only link a pairing-only entry to a connect entry on the same host
       when there is strictly ONE unambiguous connect endpoint on that host. */
    for(int i=0;i<count;i++){
        if(phones[i].has_pair&&!phones[i].has_connect){
            int matches=0,match_idx=-1;
            for(int j=0;j<list->count;j++){
                if(list->items[j].pairing)continue;
                char h[128];mdns_host_of(list->items[j].address,h,sizeof(h));
                if(!_stricmp(h,phones[i].host)){matches++;match_idx=j;}
            }
            if(matches==1){awm_copy(phones[i].connect_address,sizeof(phones[i].connect_address),list->items[match_idx].address);phones[i].has_connect=true;}
            else if(matches>1){phones[i].connect_ambiguous=true;}
        }
        /* Flag whether this wireless endpoint is already connected in ADB devices. */
        if(devices&&phones[i].has_connect){
            for(int d=0;d<devices->count;d++)if(devices->items[d].state==DEV_AUTHORIZED&&!strcmp(devices->items[d].serial,phones[i].connect_address)){phones[i].already_connected=true;break;}
        }
    }
    *phone_count=count;
}
static void summarize_mdns(const MdnsList *list,char *out,size_t cap){
    char summary[2048]="";
    for(int i=0;i<list->count;i++){
        size_t n=strlen(summary);
        snprintf(summary+n,sizeof(summary)-n,"%s%s (%s)",i?", ":"",list->items[i].address,list->items[i].pairing?"pair":"connect");
    }
    if(list->count)snprintf(out,cap,"Wireless ADB found: %s (select in Devices or see Diagnostics)",summary);
    else awm_copy(out,cap,"No wireless ADB services discovered; unlock the phone with Wireless debugging enabled.");
}
static int find_reconnect_device(const DeviceList *list,const Device *want){
    int exact=find_device(list,want->serial,want->transport_id);
    if(exact>=0&&list->items[exact].state==DEV_AUTHORIZED)return exact;
    if(want->transport==TRANSPORT_UNKNOWN)return -1;
    for(int i=0;i<list->count;i++){
        const Device *d=&list->items[i];
        if(d->state==DEV_AUTHORIZED&&!strcmp(d->serial,want->serial)&&d->transport==want->transport)return i;
    }
    return -1;
}
static void install_camera_flow(NativeManager *m){
    if(m->view.active){notice(m,"Stop capture before installing the camera source.");return;}
    m->view.op_install=true;notice(m,"Waiting for administrator approval to install the camera source…");
    wchar_t exe[AWM_PATH];path(m,exe,L"awm-camera-control.exe");
    SHELLEXECUTEINFOW sei={0};sei.cbSize=sizeof(sei);sei.fMask=SEE_MASK_NOCLOSEPROCESS;sei.hwnd=m->window;
    sei.lpVerb=L"runas";sei.lpFile=exe;sei.lpParameters=L"install-source";sei.nShow=SW_HIDE;
    if(!ShellExecuteExW(&sei)){
        DWORD err=GetLastError();m->view.op_install=false;
        notice(m,err==ERROR_CANCELLED?"Camera source installation was cancelled at the elevation prompt.":"Could not launch elevated camera source installer.");
        return;
    }
    DWORD exit_code=1;bool completed=false;
    if(sei.hProcess){
        HANDLE waits[]={sei.hProcess,m->cancel,m->quit_event};
        DWORD w=WaitForMultipleObjects(3,waits,FALSE,60000);
        if(w==WAIT_OBJECT_0){GetExitCodeProcess(sei.hProcess,&exit_code);completed=true;}
        CloseHandle(sei.hProcess);
    }
    if(!completed){m->view.op_install=false;notice(m,"Camera source installation cancelled or timed out.");return;}
    if(exit_code!=0){m->view.op_install=false;notice(m,"Camera source installation failed. Inspect permissions or retry.");return;}
    Arguments *a=calloc(1,sizeof(*a));char out[4096]={0};
    bool registered=false;
    if(a){args_add(a,exe);args_add(a,L"register-user");registered=run(m,a,NULL,out,sizeof(out),15000);free(a);}
    outputs(m);m->view.op_install=false;
    if(registered)notice(m,"Camera source installed and registered with Windows. Test in a receiving app.");
    else publish(m);
}
static bool qr_session_cancelled(NativeManager *m,uint32_t session_id){
    if(m->quit||m->stop||WaitForSingleObject(m->cancel,0)==WAIT_OBJECT_0)return true;
    if(session_id&&(LONG)session_id<=InterlockedCompareExchange(&m->cancelled_qr_session,0,0))return true;
    return false;
}
static bool adb_connect_and_confirm(NativeManager *m,Arguments *a,const wchar_t *target_w){
    char out[4096]={0},want[320]={0};
    wide_to_utf8(target_w,want,sizeof(want));
    a->count=0;adb_args(m,a,NULL);args_add(a,L"connect");args_add(a,target_w);
    if(!run_quiet(m,a,NULL,out,sizeof(out),10000,true))return false;
    /* ADB connect frequently exits 0 even on connection errors; check stdout AND confirm authorization via adb devices -l. */
    if(strstr(out,"failed to connect")||strstr(out,"cannot connect")||strstr(out,"unable to connect"))return false;
    if(!strstr(out,"connected to ")&&!strstr(out,"already connected to "))return false;
    for(int wait=0;wait<3;wait++){
        discover(m,true);
        for(int d=0;d<m->view.devices.count;d++){
            if(m->view.devices.items[d].state==DEV_AUTHORIZED&&!strcmp(m->view.devices.items[d].serial,want))return true;
        }
        if(wait+1<3){
            HANDLE waits[2]={m->cancel,m->quit_event};
            if(WaitForMultipleObjects(2,waits,FALSE,300)!=WAIT_TIMEOUT)return false;
        }
    }
    return false;
}
static bool resolve_and_connect_paired(NativeManager *m,const wchar_t *pair_addr,const wchar_t *hint_connect,Arguments *a,uint32_t qr_session){
    char pair_utf8[320]={0},pair_host[128]={0},out[4096]={0};
    if(pair_addr&&pair_addr[0]){wide_to_utf8(pair_addr,pair_utf8,sizeof(pair_utf8));mdns_host_of(pair_utf8,pair_host,sizeof(pair_host));}
    /* First try an explicitly supplied connect address if valid. */
    if(hint_connect&&hint_connect[0]&&valid_wireless_address(hint_connect)){
        discover(m,true);
        char want[320]={0};wide_to_utf8(hint_connect,want,sizeof(want));
        for(int d=0;d<m->view.devices.count;d++)if(m->view.devices.items[d].state==DEV_AUTHORIZED&&!strcmp(m->view.devices.items[d].serial,want))return true;
        if(adb_connect_and_confirm(m,a,hint_connect))return true;
    }
    /* Poll briefly for ADB auto-connect or a newly advertised unambiguous _adb-tls-connect._tcp endpoint on the same host. */
    for(int attempt=0;attempt<6;attempt++){
        if(qr_session_cancelled(m,qr_session))return false;
        discover(m,true);
        if(pair_host[0]){
            for(int d=0;d<m->view.devices.count;d++){
                const Device *dev=&m->view.devices.items[d];
                if(dev->state==DEV_AUTHORIZED&&dev->transport==TRANSPORT_WIRELESS){
                    char dh[128]={0};mdns_host_of(dev->serial,dh,sizeof(dh));
                    if(!_stricmp(dh,pair_host))return true;
                }
            }
        }
        if(m->view.features.adb_mdns&&pair_host[0]){
            a->count=0;adb_args(m,a,NULL);args_add(a,L"mdns");args_add(a,L"services");
            out[0]=0;
            if(run_quiet(m,a,NULL,out,sizeof(out),3000,true)){
                MdnsList found;parse_mdns(out,&found);
                int matches=0,match_idx=-1;
                for(int i=0;i<found.count;i++){
                    if(found.items[i].pairing)continue;
                    char h[128]={0};mdns_host_of(found.items[i].address,h,sizeof(h));
                    if(!_stricmp(h,pair_host)){matches++;match_idx=i;}
                }
                if(matches==1){
                    wchar_t wconn[320]=L"";utf8_to_wide(found.items[match_idx].address,wconn,320);
                    if(valid_wireless_address(wconn)&&adb_connect_and_confirm(m,a,wconn))return true;
                }
            }
        }
        if(attempt+1<6){
            HANDLE waits[2]={m->cancel,m->quit_event};
            if(WaitForMultipleObjects(2,waits,FALSE,400)!=WAIT_TIMEOUT)return false;
        }
    }
    return false;
}
static void handle(NativeManager *m,NativeCommand *c){
    switch(c->action){
    case N_REFRESH:m->view.op_discover=true;publish(m);tools(m);discover(m,false);correlate_mdns(&m->view.mdns,&m->view.devices,m->view.phones,&m->view.phone_count);m->view.op_discover=false;publish(m);break;
    case N_CLEAR_LOG:m->view.diagnostics[0]=0;m->view.log_entries=0;m->view.log_generation++;publish(m);break;
    case N_LIVE_SCALER:
        if(c->settings.pipeline_scaler<=3&&m->view.active&&m->hub.view){
            InterlockedExchange(&m->hub.view->live_scaler,(LONG)c->settings.pipeline_scaler);
        }
        break;
    case N_SCALERS:{
        bool valid=(c->settings.preview_scaler<=3&&c->settings.pipeline_scaler<=3&&c->settings.ui_theme<=2&&c->settings.video_buffer<=1);
        uint32_t rev=c->save_rev?c->save_rev:(m->view.settings_save_rev+1);
        if(!valid){m->view.settings_save_ok=false;m->view.settings_save_rev=rev;publish(m);break;}
        NativeSettings cand=m->view.persisted_settings;
        cand.video_buffer=c->settings.video_buffer;
        cand.ui_theme=c->settings.ui_theme;
        cand.preview_scaler=c->settings.preview_scaler;
        cand.pipeline_scaler=c->settings.pipeline_scaler;
        cand.session_flags=c->settings.session_flags;
        if((c->settings.output_width==1280&&c->settings.output_height==720&&c->settings.output_fps==30)||(c->settings.output_width==1920&&c->settings.output_height==1080&&(c->settings.output_fps==30||c->settings.output_fps==60))||(c->settings.output_width==3840&&c->settings.output_height==2160&&c->settings.output_fps==30)){
            cand.output_width=c->settings.output_width;cand.output_height=c->settings.output_height;cand.output_fps=c->settings.output_fps;
        }
        bool saved=m->view.settings_writable&&native_settings_save(&cand,m->settings_path);
        m->view.profile_saved=saved;
        m->view.settings_save_ok=saved;
        m->view.settings_save_rev=rev;
        if(saved){
            m->view.persisted_settings=cand;
            m->view.settings=cand;
            if(m->view.active&&m->hub.view)InterlockedExchange(&m->hub.view->live_scaler,(LONG)cand.pipeline_scaler);
        }
        notice(m,saved?"Settings saved.":"Settings could not be saved; existing settings preserved.");
        break;
    }
    case N_SETTINGS:if(m->view.active){notice(m,"Stop capture before changing dependency paths.");break;}m->view.op_deps=true;publish(m);if(!validate_paths(m,&c->settings)){m->view.op_deps=false;publish(m);break;}awm_wcopy(m->view.settings.adb,AWM_PATH,c->settings.adb);awm_wcopy(m->view.settings.scrcpy,AWM_PATH,c->settings.scrcpy);save_settings(m);m->view.capabilities_serial[0]=0;m->view.capabilities_camera_ok=false;m->view.capabilities_screen_ok=false;m->view.op_deps=false;tools(m);discover(m,false);break;
    case N_PROBE:probe(m,c->device,c->capture.kind);break;
    case N_START:{if(c->epoch!=m->epoch)break;m->desired=true;m->retries=0;NativeCaptureProfile p;if(c->use_capture)p=c->capture;else native_capture_from_legacy(&p,&c->profile);start(m,c->device,p,c->epoch);break;}
    case N_LIVE_TRANSFORM:{
        NativeCaptureProfile p;if(c->use_capture)p=c->capture;else native_capture_from_legacy(&p,&c->profile);
        char err[1024];if(!native_capture_validate(&p,&m->selected,&m->view.features,err,sizeof(err))){notice(m,err);break;}
        m->profile.rotation=p.rotation;m->profile.mirror=p.mirror;m->profile.framing=p.framing;m->view.active_profile=m->profile;
        if(m->view.active&&m->hub.view){
            InterlockedExchange(&m->hub.view->live_rotate,p.rotation);
            InterlockedExchange(&m->hub.view->live_mirror,p.mirror?1:0);
            InterlockedExchange(&m->hub.view->live_framing,(LONG)p.framing);
        }
        native_capture_set(&m->view.settings,m->selected.serial,&m->profile);save_settings(m);publish(m);break;
    }
    case N_RESTART:{
        if(c->epoch!=m->epoch)break;
        NativeCaptureProfile p;if(c->use_capture)p=c->capture;else native_capture_from_legacy(&p,&c->profile);
        Device d=c->device;
        char err[1024]={0},note[1024]={0};bool reject=false;
        if(!selected(m,&d)){reject=true;}
        else if(!native_capture_validate(&p,&d,&m->view.features,err,sizeof(err))){notice(m,err);reject=true;}
        else if(p.audio&&!m->view.microphone_installed){notice(m,"Phone microphone output unavailable: our signed driver is not installed. Choose Audio Off explicitly for video-only capture.");reject=true;}
        else if(capabilities_ready(m,&d,p.kind)&&!native_capture_declared(&p,&m->view.capabilities,&m->view.displays,note,sizeof(note))){notice(m,note);reject=true;}
        if(reject){
            /* Issue #6: restore committed running phase & notify UI to roll back controls. */
            m->view.phase=m->view.active?N_RUNNING:N_IDLE;m->view.op_session=m->view.active;m->view.restart_rejected_rev++;publish(m);break;
        }
        if(m->view.active){m->desired=false;stop(m,"Restarting capture with updated settings…",false);}
        if(!capabilities_ready(m,&d,p.kind))probe(m,d,p.kind);
        if(c->epoch==m->epoch&&!m->stop&&WaitForSingleObject(m->cancel,0)!=WAIT_OBJECT_0){m->desired=true;m->retries=0;start(m,d,p,c->epoch);}
        break;
    }
    case N_PROFILE:{NativeCaptureProfile p;if(c->use_capture)p=c->capture;else native_capture_from_legacy(&p,&c->profile);char err[1024];if(native_capture_validate(&p,&c->device,&m->view.features,err,sizeof(err))){native_capture_set(&m->view.settings,c->device.serial,&p);save_settings(m);publish(m);}else notice(m,err);break;}
    case N_REGISTER:{m->view.op_install=true;publish(m);Arguments *a=calloc(1,sizeof(*a));char out[4096];wchar_t exe[AWM_PATH];path(m,exe,L"awm-camera-control.exe");args_add(a,exe);args_add(a,L"register-user");if(run(m,a,NULL,out,sizeof(out),15000))notice(m,out);free(a);outputs(m);m->view.op_install=false;publish(m);break;}
    case N_INSTALL_CAMERA:install_camera_flow(m);break;
    case N_MDNS_QUIET:{
        if(m->view.active||m->view.op_pair_connect||!m->view.features.adb_mdns||!guard_checked(m,true))break;
        Arguments *a=calloc(1,sizeof(*a));char out[4096]={0};if(!a)break;
        adb_args(m,a,NULL);args_add(a,L"mdns");args_add(a,L"services");
        if(run_quiet(m,a,NULL,out,sizeof(out),4000,true)){
            MdnsList next;parse_mdns(out,&next);
            MdnsPhone phones[AWM_MDNS_MAX];int pcount=0;correlate_mdns(&next,&m->view.devices,phones,&pcount);
            if(memcmp(&next,&m->view.mdns,sizeof(next))||pcount!=m->view.phone_count||memcmp(phones,m->view.phones,sizeof(phones))){
                m->view.mdns=next;memcpy(m->view.phones,phones,sizeof(phones));m->view.phone_count=pcount;publish(m);
            }
        }
        free(a);break;
    }
    case N_QR_PAIR:{
        /* Pair with QR: session-isolated, cancellable at any point including queued commands,
           and follows pairing with automatic endpoint resolution + connect. */
        uint32_t sid=c->qr_session;
        if(qr_session_cancelled(m,sid))break;
        if(!guard(m)||!m->view.features.adb_pair||!m->view.features.adb_mdns){
            if(!qr_session_cancelled(m,sid)){m->view.qr_result_session=sid;m->view.qr_paired=false;m->view.qr_failed=true;awm_copy(m->view.qr_status,sizeof(m->view.qr_status),"ADB pairing or mDNS unavailable.");publish(m);}
            break;
        }
        EnterCriticalSection(&m->lock);m->active_qr_session=sid;LeaveCriticalSection(&m->lock);
        m->view.op_pair_connect=true;m->view.qr_result_session=sid;m->view.qr_paired=false;m->view.qr_failed=false;awm_copy(m->view.qr_status,sizeof(m->view.qr_status),"Waiting for your phone...");publish(m);
        char svc_want[128]={0},pass[96]={0},out[4096]={0};wide_to_utf8(c->address,svc_want,sizeof(svc_want));wide_to_utf8(c->code,pass,sizeof(pass));strcat_s(pass,sizeof(pass),"\n");
        Arguments *a=calloc(1,sizeof(*a));wchar_t pair_addr[128]=L"";
        if(a&&svc_want[0]&&!qr_session_cancelled(m,sid)){
            adb_args(m,a,NULL);args_add(a,L"mdns");args_add(a,L"services");
            if(run_quiet(m,a,NULL,out,sizeof(out),3000,true)&&!qr_session_cancelled(m,sid)){
                MdnsList found;parse_mdns(out,&found);
                for(int i=0;i<found.count;i++){
                    if(found.items[i].pairing&&!strcmp(found.items[i].name,svc_want)){utf8_to_wide(found.items[i].address,pair_addr,128);break;}
                }
            }
            if(pair_addr[0]&&valid_wireless_address(pair_addr)&&!qr_session_cancelled(m,sid)){
                m->view.qr_result_session=sid;awm_copy(m->view.qr_status,sizeof(m->view.qr_status),"Pairing with phone...");publish(m);
                a->count=0;adb_args(m,a,NULL);args_add(a,L"pair");args_add(a,pair_addr);
                if(run_quiet(m,a,pass,out,sizeof(out),15000,true)&&!qr_session_cancelled(m,sid)){
                    m->view.qr_result_session=sid;awm_copy(m->view.qr_status,sizeof(m->view.qr_status),"Paired! Connecting...");publish(m);
                    bool conn=resolve_and_connect_paired(m,pair_addr,NULL,a,sid);
                    if(!qr_session_cancelled(m,sid)){
                        m->view.qr_result_session=sid;m->view.qr_paired=true;
                        discover(m,false);correlate_mdns(&m->view.mdns,&m->view.devices,m->view.phones,&m->view.phone_count);
                        notice(m,conn?"QR pairing and wireless connection completed.":"QR pairing completed. Select the device or connect using the address shown on the phone.");
                    }
                }else if(!qr_session_cancelled(m,sid)){
                    m->view.qr_result_session=sid;m->view.qr_failed=true;awm_copy(m->view.qr_status,sizeof(m->view.qr_status),"Pairing failed. Try again.");
                }
            }
        }
        SecureZeroMemory(pass,sizeof(pass));free(a);EnterCriticalSection(&m->lock);m->active_qr_session=0;LeaveCriticalSection(&m->lock);m->view.op_pair_connect=false;publish(m);break;
    }
    case N_PAIR:case N_CONNECT:case N_DISCONNECT:case N_MDNS:{
        if(!guard(m))break;if(c->action!=N_MDNS&&!valid_wireless_address(c->address)){notice(m,"Enter a valid address and port. Pairing and connection ports can differ.");break;}
        if(c->action==N_PAIR&&(!m->view.features.adb_pair||!valid_pairing_code(c->code))){notice(m,"Pairing requires a supported ADB and a six digit phone pairing code.");break;}
        m->view.op_pair_connect=true;publish(m);
        Arguments *a=calloc(1,sizeof(*a));char out[4096],code[64]={0};adb_args(m,a,NULL);
        if(c->action==N_MDNS){args_add(a,L"mdns");args_add(a,L"services");}else{args_add(a,c->action==N_PAIR?L"pair":c->action==N_CONNECT?L"connect":L"disconnect");args_add(a,c->address);}
        if(c->action==N_PAIR){wide_to_utf8(c->code,code,sizeof(code));strcat_s(code,sizeof(code),"\n");}
        if(run(m,a,c->action==N_PAIR?code:NULL,out,sizeof(out),15000)){
            if(c->action==N_MDNS){char summary[2048];log_text(m,out);parse_mdns(out,&m->view.mdns);correlate_mdns(&m->view.mdns,&m->view.devices,m->view.phones,&m->view.phone_count);summarize_mdns(&m->view.mdns,summary,sizeof(summary));notice(m,summary);}
            else if(c->action==N_PAIR){
                bool conn=resolve_and_connect_paired(m,c->address,c->connect_address,a,0);
                if(conn)notice(m,"Pairing and wireless connection completed.");
                else notice(m,"Pairing completed; connect using the connection address/port shown on the phone.");
            }else notice(m,out);
        }
        SecureZeroMemory(code,sizeof(code));free(a);m->view.op_pair_connect=false;discover(m,false);correlate_mdns(&m->view.mdns,&m->view.devices,m->view.phones,&m->view.phone_count);publish(m);break;}
    default:break;}
}
static DWORD WINAPI worker(void *context){
    NativeManager *m=context;CoInitializeEx(NULL,COINIT_MULTITHREADED);MFStartup(MF_VERSION,MFSTARTUP_FULL);tools(m);discover(m,true);
    NativeCommand *c=calloc(1,sizeof(*c));
    while(!m->quit){
        if(InterlockedExchange(&m->stop,0)){m->desired=false;m->retry_at=0;stop(m,"Stopped. Camera receivers get the stopped state; no phone audio is forwarded.",false);ResetEvent(m->cancel);}
        if(InterlockedExchange(&m->cancel_op,0)){ResetEvent(m->cancel);if(!m->view.active&&m->view.phase!=N_RECONNECTING){m->view.op_probe=m->view.op_pair_connect=m->view.op_deps=m->view.op_install=false;notice(m,"Operation cancelled.");}}
        bool has=false;
        if(c){EnterCriticalSection(&m->lock);if(m->count){*c=m->queue[0];memmove(m->queue,m->queue+1,(--m->count)*sizeof(*c));SecureZeroMemory(&m->queue[m->count],sizeof(m->queue[0]));has=true;}LeaveCriticalSection(&m->lock);}
        if(has){handle(m,c);SecureZeroMemory(c,sizeof(*c));}
        if(m->view.active){
            char out[8192];while(process_read(&m->capture,out,sizeof(out)))log_text(m,out);while(process_read(&m->host,out,sizeof(out)))log_text(m,out);
            if(!process_alive(&m->capture)||!process_alive(&m->host))stop(m,"An owned capture process exited. Phone outputs stopped.",true);
            else if(m->hub.view){AwmFrameHub *h=m->hub.view;uint64_t now_tick=GetTickCount64();m->view.frames=h->video_frames;m->view.audio_samples=h->audio_frames;m->view.peak=h->microphone_peak;long index=InterlockedCompareExchange(&h->published,0,0);if(index>=0&&index<2){m->view.width=h->slots[index].width;m->view.height=h->slots[index].height;}
                bool live=awm_hub_live(&m->hub,now_tick);m->view.source_live=live;m->view.microphone_forwarding=live&&m->profile.audio&&h->microphone_live&&h->microphone_driver&&!m->muted;uint64_t hb=*(volatile uint64_t *)&h->heartbeat_ms;m->view.content_age_ms=(hb&&now_tick>hb)?now_tick-hb:0;m->view.video_epoch=h->video_epoch;m->view.camera_requests=h->camera_requests;m->view.repeated_samples=h->repeated_samples;
                m->view.request_width=(uint32_t)InterlockedCompareExchange(&h->request_width,0,0);
                m->view.request_height=(uint32_t)InterlockedCompareExchange(&h->request_height,0,0);
                m->view.request_format=(uint32_t)InterlockedCompareExchange(&h->request_format,0,0);
                m->view.decode_hw=InterlockedCompareExchange(&h->decode_hw,0,0);
                m->view.active_camera_clients=InterlockedCompareExchange(&h->active_camera_clients,0,0);
                m->view.decode_us_mean=h->decode_us_mean;m->view.convert_us_mean=h->convert_us_mean;m->view.decode_us_last=h->decode_us_last;m->view.convert_us_last=h->convert_us_last;m->view.playout_delay_us=h->playout_delay_us;
                bool healthy=live&&(!m->profile.audio||(h->microphone_live&&h->microphone_driver));
                if(healthy&&m->view.phase==N_STARTING){m->view.phase=N_RUNNING;m->retries=0;m->unlive_since=0;}
                awm_copy(m->view.camera_status,512,live?(m->profile.kind==CAPTURE_SCREEN&&m->view.content_age_ms>1000?"Screen connected - no new content updates":"Source frames available"):"Waiting for a valid source frame");
                awm_copy(m->view.mic_status,512,!m->profile.audio?"Phone microphone disabled":h->microphone_live&&h->microphone_driver?"Phone PCM forwarded to our driver; test its Windows endpoint.":"Waiting for microphone / driver");
                if(m->view.phase==N_STARTING){if(now_tick-m->start_at>15000&&!healthy)stop(m,"Capture did not deliver required video/audio before its startup deadline.",true);}
                else if(healthy){m->unlive_since=0;}
                else{if(!m->unlive_since)m->unlive_since=now_tick;else if(now_tick-m->unlive_since>5000)stop(m,"Capture source stopped delivering required video/audio.",true);}
            }publish(m);
        }
        if(InterlockedExchange(&m->discover_needed,0)||GetTickCount64()>=m->discover_at)discover(m,true);
        if(GetTickCount64()>=m->outputs_at){outputs(m);if(m->view.active&&m->profile.audio&&!m->view.microphone_installed)stop(m,"Required own microphone endpoint disappeared; phone outputs stopped.",true);publish(m);}
        if(m->retry_at&&GetTickCount64()>=m->retry_at){
            m->retry_at=0;
            if(m->desired&&!m->stop){
                int i=find_reconnect_device(&m->view.devices,&m->selected);
                if(i<0&&m->selected.transport==TRANSPORT_WIRELESS){
                    /* Wireless ADB endpoints drop out of `adb devices` after a Wi-Fi blip
                       until re-attached. Re-connect strictly to the exact same selected address. */
                    wchar_t waddr[320];utf8_to_wide(m->selected.serial,waddr,320);
                    if(valid_wireless_address(waddr)&&guard_checked(m,true)){
                        Arguments *ca=calloc(1,sizeof(*ca));char cout[1024]={0};
                        if(ca){adb_args(m,ca,NULL);args_add(ca,L"connect");args_add(ca,waddr);run_quiet(m,ca,NULL,cout,sizeof(cout),4000,true);free(ca);}
                        discover(m,true);
                        i=find_reconnect_device(&m->view.devices,&m->selected);
                    }
                }
                if(i>=0){
                    Device matched=m->view.devices.items[i];
                    bool changed=strcmp(matched.transport_id,m->selected.transport_id)!=0||!capabilities_ready(m,&matched,m->profile.kind);
                    m->selected=matched;
                    if(changed)probe(m,m->selected,m->profile.kind);
                    if(m->desired&&!m->stop&&WaitForSingleObject(m->cancel,0)!=WAIT_OBJECT_0)start(m,m->selected,m->profile,m->epoch);
                }else if(m->retries<3){m->retry_at=GetTickCount64()+3000;m->retries++;m->view.phase=N_RECONNECTING;}
                else m->desired=false;
            }
        }
        WaitForSingleObject(m->wake,100);
    }
    free(c);m->desired=false;stop(m,"Manager closed.",false);MFShutdown();CoUninitialize();return 0;
}
NativeManager *native_manager_create_at(HWND window,const wchar_t *settings,const wchar_t *components){
    NativeManager *m=calloc(1,sizeof(*m));if(!m)return NULL;InitializeCriticalSection(&m->lock);m->window=window;m->zoom_milli=1000;m->pan_x_milli=500;m->pan_y_milli=500;m->wake=CreateEventW(NULL,FALSE,FALSE,NULL);m->cancel=CreateEventW(NULL,TRUE,FALSE,NULL);m->quit_event=CreateEventW(NULL,TRUE,FALSE,NULL);m->injected=components!=NULL;GetModuleFileNameW(NULL,m->directory,AWM_PATH);PathRemoveFileSpecW(m->directory);
    native_settings_defaults(&m->view.settings);if(settings)awm_wcopy(m->settings_path,AWM_PATH,settings);else native_settings_path(m->settings_path);if(components)awm_wcopy(m->directory,AWM_PATH,components);m->view.settings_writable=native_settings_load(&m->view.settings,m->settings_path)||!path_is_file(m->settings_path);m->view.persisted_settings=m->view.settings;if(!m->view.settings_writable)awm_copy(m->view.notice,sizeof(m->view.notice),"Existing settings were rejected and will not be overwritten.");awm_copy(m->view.camera_status,512,"Camera stopped");awm_copy(m->view.mic_status,512,"Microphone stopped");m->shared=m->view;m->thread=CreateThread(NULL,0,worker,m,0,NULL);
    if(!m->injected)m->tracker_thread=CreateThread(NULL,0,adb_tracker_proc,m,0,NULL);
    return m;
}
NativeManager *native_manager_create(HWND window){return native_manager_create_at(window,NULL,NULL);}
void native_manager_begin_close(NativeManager *m){if(!m)return;InterlockedExchange(&m->quit,1);SetEvent(m->quit_event);SetEvent(m->cancel);SetEvent(m->wake);NativeCommand c={0};c.action=N_STOP;native_manager_send(m,&c);}
bool native_manager_closed(NativeManager *m){return !m||(WaitForSingleObject(m->thread,0)==WAIT_OBJECT_0&&(!m->tracker_thread||WaitForSingleObject(m->tracker_thread,0)==WAIT_OBJECT_0));}
void native_manager_destroy(NativeManager *m){if(!m)return;native_manager_begin_close(m);if(m->tracker_thread){WaitForSingleObject(m->tracker_thread,INFINITE);CloseHandle(m->tracker_thread);}WaitForSingleObject(m->thread,INFINITE);CloseHandle(m->thread);CloseHandle(m->quit_event);CloseHandle(m->cancel);CloseHandle(m->wake);DeleteCriticalSection(&m->lock);free(m);}
bool native_manager_send(NativeManager *m,const NativeCommand *c){
    if(c->action==N_STOP){InterlockedIncrement(&m->epoch);InterlockedExchange(&m->stop,1);SetEvent(m->cancel);wchar_t mapping[200];EnterCriticalSection(&m->lock);awm_wcopy(mapping,200,m->shared.mapping_name);m->shared.phase=N_STOPPING;m->shared.source_live=m->shared.microphone_forwarding=false;InterlockedIncrement64(&m->revision);LeaveCriticalSection(&m->lock);AwmHub h={0};if(mapping[0]&&awm_hub_open_named(&h,false,mapping)){awm_hub_stop(&h);awm_hub_close(&h);}SetEvent(m->wake);if(m->window)PostMessageW(m->window,NATIVE_UPDATE,0,0);return true;}
    if(c->action==N_CANCEL_OP){InterlockedExchange(&m->cancel_op,1);SetEvent(m->cancel);SetEvent(m->wake);return true;}
    EnterCriticalSection(&m->lock);bool ok=m->count<8;if(ok){m->queue[m->count]=*c;m->queue[m->count].epoch=m->epoch;m->count++;if((c->action==N_START&&!m->shared.active)||c->action==N_RESTART){m->shared.phase=N_STARTING;m->shared.busy=true;InterlockedIncrement64(&m->revision);}}LeaveCriticalSection(&m->lock);if(ok){SetEvent(m->wake);if(m->window)PostMessageW(m->window,NATIVE_UPDATE,0,0);}return ok;
}
void native_manager_cancel_qr(NativeManager *m,uint32_t session_id){
    if(!m)return;
    LONG prev=InterlockedCompareExchange(&m->cancelled_qr_session,0,0);
    while((LONG)session_id>prev){
        LONG cur=InterlockedCompareExchange(&m->cancelled_qr_session,(LONG)session_id,prev);
        if(cur==prev)break;
        prev=cur;
    }
    bool cancel_active=false;
    EnterCriticalSection(&m->lock);
    int dst=0;
    for(int i=0;i<m->count;i++){
        if(m->queue[i].action==N_QR_PAIR&&m->queue[i].qr_session<=session_id){
            SecureZeroMemory(&m->queue[i],sizeof(m->queue[i]));
            continue;
        }
        if(dst!=i)m->queue[dst]=m->queue[i];
        dst++;
    }
    for(int i=dst;i<m->count;i++)SecureZeroMemory(&m->queue[i],sizeof(m->queue[i]));
    m->count=dst;
    cancel_active=(m->active_qr_session!=0&&m->active_qr_session<=session_id);
    LeaveCriticalSection(&m->lock);
    if(cancel_active){InterlockedExchange(&m->cancel_op,1);SetEvent(m->cancel);SetEvent(m->wake);}
}
void native_manager_snapshot(NativeManager *m,NativeView *v){EnterCriticalSection(&m->lock);*v=m->shared;LeaveCriticalSection(&m->lock);}
void native_manager_set_mute(NativeManager *m,bool muted){
    if(!m)return;
    EnterCriticalSection(&m->lock);
    m->muted=muted;m->view.muted=muted;m->shared.muted=muted;
    if(m->hub.view)InterlockedExchange(&m->hub.view->muted,muted?1:0);
    InterlockedIncrement64(&m->revision);
    LeaveCriticalSection(&m->lock);
    if(m->window)PostMessageW(m->window,NATIVE_UPDATE,0,0);
}
void native_manager_set_zoom(NativeManager *m,float zoom,float pan_x,float pan_y){
    if(!m)return;
    if(!(zoom>=1.0f))zoom=1.0f;if(zoom>8.0f)zoom=8.0f;
    if(!(pan_x>=0.0f&&pan_x<=1.0f))pan_x=0.5f;if(!(pan_y>=0.0f&&pan_y<=1.0f))pan_y=0.5f;
    long zm=(long)(zoom*1000.0f+0.5f),pxm=(long)(pan_x*1000.0f+0.5f),pym=(long)(pan_y*1000.0f+0.5f);
    if(zm<1000)zm=1000;if(zm>8000)zm=8000;
    if(pxm<0)pxm=0;if(pxm>1000)pxm=1000;if(pym<0)pym=0;if(pym>1000)pym=1000;
    EnterCriticalSection(&m->lock);
    m->zoom_milli=zm;m->pan_x_milli=pxm;m->pan_y_milli=pym;
    if(m->hub.view){
        InterlockedExchange(&m->hub.view->live_zoom_milli,zm);
        InterlockedExchange(&m->hub.view->live_pan_x_milli,pxm);
        InterlockedExchange(&m->hub.view->live_pan_y_milli,pym);
    }
    LeaveCriticalSection(&m->lock);
}
uint64_t native_manager_revision(NativeManager *m){return m?(uint64_t)InterlockedCompareExchange64(&m->revision,0,0):0;}
