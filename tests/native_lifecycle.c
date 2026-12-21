/* CLEARLY LABELED FAKES. No phone, camera device or microphone delivery proof. */
#include "../src/native/manager.h"
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int failed,checks;
#define CHECK(c) do{checks++;if(!(c)){printf("FAIL line %d %s\n",__LINE__,#c);failed++;}}while(0)
static bool has(int n,wchar_t **args,const wchar_t *s){for(int i=1;i<n;i++)if(!wcscmp(args[i],s))return true;return false;}
static int fake(int argc,wchar_t **args){
    wchar_t self[AWM_PATH];GetModuleFileNameW(NULL,self,AWM_PATH);wchar_t *base=PathFindFileNameW(self);
    if(!wcscmp(base,L"adb.exe")){
        if(has(argc,args,L"version"))puts("Android Debug Bridge version 1.0.41\nVersion FAKE TEST ADB");
        else if(has(argc,args,L"help"))puts("pair HOST[:PORT]\nmdns services");
        else if(has(argc,args,L"mdns"))puts("List of discovered mdns services\nadb-FAKE-pair\t_adb-tls-pairing._tcp\t192.168.0.132:37111\nadb-FAKE-1234\t_adb-tls-connect._tcp\t192.168.0.132:46875");
        else if(has(argc,args,L"pair"))puts("Successfully paired to 192.168.0.132:37111");
        else if(has(argc,args,L"connect")){
            wchar_t drop_marker[AWM_PATH];
            if(GetEnvironmentVariableW(L"AWM_TEST_WIRELESS_DROPPED",drop_marker,AWM_PATH)&&has(argc,args,L"192.168.0.132:46875"))DeleteFileW(drop_marker);
            puts("connected to 192.168.0.132:46875");
        }
        else if(has(argc,args,L"devices")){wchar_t offline[4],replug[4],wireless[4],marker[AWM_PATH];
            if(GetEnvironmentVariableW(L"AWM_TEST_ADB_FAIL_ONCE",marker,AWM_PATH)&&GetFileAttributesW(marker)!=INVALID_FILE_ATTRIBUTES){DeleteFileW(marker);return 1;}
            if(GetEnvironmentVariableW(L"AWM_TEST_WIRELESS",wireless,4)){
                if(GetEnvironmentVariableW(L"AWM_TEST_WIRELESS_DROPPED",marker,AWM_PATH)&&GetFileAttributesW(marker)!=INVALID_FILE_ATTRIBUTES)puts("List of devices attached\nFIRST offline model:Same transport_id:7");
                else puts("List of devices attached\nFIRST offline model:Same transport_id:7\n192.168.0.132:46875 device model:Pixel transport_id:12");
            }
            else if(GetEnvironmentVariableW(L"AWM_TEST_OFFLINE",offline,4))puts("List of devices attached\nFIRST device model:Same transport_id:7\nSELECTED offline model:Same transport_id:8");
            else if(GetEnvironmentVariableW(L"AWM_TEST_REPLUG",replug,4))puts("List of devices attached\nFIRST offline model:Same transport_id:7\nSELECTED device usb:2 model:Same transport_id:9");
            else puts("List of devices attached\nFIRST offline model:Same transport_id:7\nSELECTED device usb:1 model:Same transport_id:8");
        }
        else if(has(argc,args,L"ro.build.version.sdk"))puts("37");else if(has(argc,args,L"ro.build.version.release"))puts("FAKE 17");return 0;
    }
    if(!wcscmp(base,L"scrcpy.exe")){
        if(has(argc,args,L"--version")){wchar_t ver[32];if(GetEnvironmentVariableW(L"AWM_TEST_SCRCPY_VER",ver,32))wprintf(L"%s\n",ver);else puts("scrcpy 5.0.1 FAKE TEST");}
        else if(has(argc,args,L"--help"))puts("--video-source= --camera-id= --camera-fps= --no-downsize-on-error --display-orientation= --window-width= --window-height= --require-audio --list-cameras --list-camera-sizes --list-encoders --list-displays --max-fps= --capture-orientation=");
        else{
            if(has(argc,args,L"--list-encoders"))puts("--video-codec=h264 --video-encoder=fake.encoder (hw)");
            if(has(argc,args,L"--list-displays"))puts("List of displays:\n--display-id=0 (1344x2992)");
            if(has(argc,args,L"--list-camera-sizes"))puts("--camera-id=5 (back, 1920x1080, fps={30, 60})\n - 1920x1080");
        }
        return 0;
    }
    if(!wcscmp(base,L"awm-media-host.exe")){
        const wchar_t *mapping=AWM_FRAME_MAPPING;int rot=0;unsigned scaler=0,framing=0;bool mir=false;
        for(int i=1;i<argc;i++){
            if(!wcscmp(args[i],L"--mapping")&&i+1<argc)mapping=args[++i];
            else if(!wcscmp(args[i],L"--rotate")&&i+1<argc)rot=_wtoi(args[++i]);
            else if(!wcscmp(args[i],L"--scaler")&&i+1<argc)scaler=(unsigned)_wtoi(args[++i]);
            else if(!wcscmp(args[i],L"--framing")&&i+1<argc)framing=(unsigned)_wtoi(args[++i]);
            else if(!wcscmp(args[i],L"--mirror"))mir=true;
        }
        AwmHub hub={0};if(!awm_hub_open_named(&hub,true,mapping))return 1;hub.view->source_kind=has(argc,args,L"--screen")?1:0;
        InterlockedExchange(&hub.view->live_rotate,rot);InterlockedExchange(&hub.view->live_mirror,mir?1:0);
        InterlockedExchange(&hub.view->live_framing,(LONG)framing);InterlockedExchange(&hub.view->live_scaler,(LONG)scaler);
        BYTE p[16*16*4];memset(p,19,sizeof(p));
        ULONGLONG end=GetTickCount64()+20000;
        while(!hub.view->stop&&GetTickCount64()<end){
            awm_hub_publish(&hub,p,16,16,123);
            if(hub.stop_event){if(WaitForSingleObject(hub.stop_event,33)==WAIT_OBJECT_0)break;}else Sleep(33);
        }
        awm_hub_stop(&hub);awm_hub_close(&hub);return 0;
    }
    if(!wcscmp(base,L"scrcpy-awm.exe")){if(has(argc,args,L"--version")){puts("AWM export protocol 3 / FAKE TEST upstream client");return 0;}wchar_t fail[4];if(GetEnvironmentVariableW(L"AWM_TEST_CHILD_FAIL",fail,4))return 33;Sleep(20000);return 0;}
    return -1;
}
static bool wait_state(NativeManager *m,NativeView *v,int goal,unsigned timeout){
    ULONGLONG end=GetTickCount64()+timeout;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(goal==0&&!v->busy&&v->devices.count==2)return true;if(goal==1&&v->active&&v->frames>1&&v->phase==N_RUNNING)return true;if(goal==2&&!v->active&&!v->busy)return true;if(goal==3&&v->capabilities_camera_ok&&v->capabilities.camera_count==1&&!v->busy)return true;if(goal==4&&!v->active&&strstr(v->notice,"exited"))return true;Sleep(20);}return false;
}
int wmain(int argc,wchar_t **args){
    int child=fake(argc,args);if(child>=0)return child;platform_init();CoInitializeEx(NULL,COINIT_MULTITHREADED);
    wchar_t tmp[AWM_PATH],dir[AWM_PATH],self[AWM_PATH],settings[AWM_PATH],p[AWM_PATH];GetTempPathW(AWM_PATH,tmp);swprintf(dir,AWM_PATH,L"%sAWM-fakes-%lu-日本語",tmp,GetCurrentProcessId());CreateDirectoryW(dir,NULL);GetModuleFileNameW(NULL,self,AWM_PATH);
    const wchar_t *files[]={L"adb.exe",L"scrcpy.exe",L"scrcpy-awm.exe",L"awm-media-host.exe"};for(int i=0;i<4;i++){swprintf(p,AWM_PATH,L"%s\\%s",dir,files[i]);CHECK(CopyFileW(self,p,FALSE));}
    swprintf(settings,AWM_PATH,L"%s\\settings.dpapi",dir);NativeSettings *s=calloc(1,sizeof(*s));s->magic=0x324D5741;s->version=6;s->output_width=1920;s->output_height=1080;s->output_fps=30;swprintf(s->adb,AWM_PATH,L"%s\\adb.exe",dir);swprintf(s->scrcpy,AWM_PATH,L"%s\\scrcpy.exe",dir);CHECK(native_settings_save(s,settings));free(s);
    NativeManager *m=native_manager_create_at(NULL,settings,dir);NativeView *v=calloc(1,sizeof(*v));CHECK(wait_state(m,v,0,10000));CHECK(v->outputs_checked&&!v->source_live&&!v->microphone_forwarding);NativeCommand *c=calloc(1,sizeof(*c));c->device=v->devices.items[1];CHECK(!strcmp(c->device.serial,"SELECTED"));
    /* Single-pass probe populates BOTH camera and screen capabilities in one invocation. */
    c->action=N_PROBE;c->capture.kind=CAPTURE_CAMERA;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,3,5000));
    CHECK(v->capabilities_camera_ok&&v->capabilities_screen_ok&&v->displays.count==1&&v->capabilities.encoder_count==1);
    profile_default(&c->profile,0);awm_copy(c->profile.camera_id,80,"5");c->profile.audio=false;
    c->action=N_START;CHECK(native_manager_send(m,c));c->action=N_STOP;CHECK(native_manager_send(m,c));Sleep(300);CHECK(wait_state(m,v,2,5000));CHECK(!v->active);/* Cancelled generation must not resurrect. */
    c->action=N_START;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,1,5000));CHECK(v->source_live&&!v->microphone_forwarding&&v->phase==N_RUNNING);CHECK(wcsstr(v->command,L"SELECTED")&&!wcsstr(v->command,L"FIRST"));c->action=N_STOP;CHECK(native_manager_send(m,c));Sleep(100);CHECK(wait_state(m,v,2,5000));CHECK(!v->source_live&&!v->microphone_forwarding);
    SetEnvironmentVariableW(L"AWM_TEST_CHILD_FAIL",L"1");c->action=N_START;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,4,5000));SetEnvironmentVariableW(L"AWM_TEST_CHILD_FAIL",NULL);CHECK(!v->active);CHECK(!v->source_live&&!v->microphone_forwarding&&v->phase==N_ERROR);AwmHub hub={0};CHECK(!awm_hub_open(&hub,false));
    c->action=N_START;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,1,5000));SetEnvironmentVariableW(L"AWM_TEST_OFFLINE",L"1");c->action=N_REFRESH;CHECK(native_manager_send(m,c));Sleep(100);CHECK(wait_state(m,v,2,6000));CHECK(strstr(v->notice,"lost authorization")!=NULL&&!v->active);CHECK(!v->source_live&&!v->microphone_forwarding);CHECK(!awm_hub_open(&hub,false));SetEnvironmentVariableW(L"AWM_TEST_OFFLINE",NULL);
    c->action=N_REFRESH;CHECK(native_manager_send(m,c));Sleep(100);CHECK(wait_state(m,v,0,10000));c->device=v->devices.items[1];
    AwmHub old_reader={0};wchar_t previous[200]=L"";
    /* Single probe enables alternating camera and screen starts without re-probing. */
    c->action=N_PROBE;c->capture.kind=CAPTURE_CAMERA;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,3,5000));
    for(int iteration=0;iteration<10;iteration++){
        CaptureKind kind=iteration%2?CAPTURE_CAMERA:CAPTURE_SCREEN;
        native_capture_default(&c->capture,kind,0);c->capture.audio=false;c->capture.screen.display_id=0;awm_copy(c->capture.camera.id,80,"5");c->use_capture=true;c->action=N_START;
        CHECK(native_manager_send(m,c)&&wait_state(m,v,1,5000));CHECK(wcscmp(previous,v->mapping_name)!=0);
        CHECK(wcsstr(v->command,kind==CAPTURE_SCREEN?L"--video-source=display":L"--video-source=camera")!=NULL);
        if(old_reader.view){CHECK(!awm_hub_live(&old_reader,GetTickCount64()));awm_hub_close(&old_reader);}
        CHECK(awm_hub_open_named(&old_reader,false,v->mapping_name));awm_wcopy(previous,200,v->mapping_name);c->action=N_STOP;
        CHECK(native_manager_send(m,c));CHECK(!awm_hub_live(&old_reader,GetTickCount64()));CHECK(wait_state(m,v,2,5000));
    }
    awm_hub_close(&old_reader);
    /* Live transform (rotation/mirror/framing + live pipeline scaler) applies without restarting capture. */
    native_capture_default(&c->capture,CAPTURE_CAMERA,0);c->capture.audio=false;awm_copy(c->capture.camera.id,80,"5");c->use_capture=true;c->action=N_START;
    CHECK(native_manager_send(m,c)&&wait_state(m,v,1,5000));
    wchar_t live_map[200];awm_wcopy(live_map,200,v->mapping_name);
    AwmHub live_hub={0};CHECK(awm_hub_open_named(&live_hub,false,live_map));
    c->capture.rotation=90;c->capture.mirror=true;c->capture.framing=FRAME_FILL;c->action=N_LIVE_TRANSFORM;
    CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+3000;bool applied=false;while(GetTickCount64()<end){if(live_hub.view->live_rotate==90&&live_hub.view->live_mirror==1&&live_hub.view->live_framing==FRAME_FILL){applied=true;break;}Sleep(20);}CHECK(applied);}
    native_manager_snapshot(m,v);CHECK(v->active&&!wcscmp(v->mapping_name,live_map));
    /* Live output scaler updates running hub WITHOUT persisting to disk before explicit Save */
    unsigned persisted_before=v->persisted_settings.pipeline_scaler;
    c->action=N_LIVE_SCALER;c->settings.pipeline_scaler=3;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+3000;bool applied=false;while(GetTickCount64()<end){if(live_hub.view->live_scaler==3){applied=true;break;}Sleep(20);}CHECK(applied);}
    native_manager_snapshot(m,v);CHECK(v->persisted_settings.pipeline_scaler==persisted_before);
    native_manager_set_zoom(m,2.5f,0.25f,0.75f);
    CHECK(live_hub.view->live_zoom_milli==2500&&live_hub.view->live_pan_x_milli==250&&live_hub.view->live_pan_y_milli==750);
    native_manager_set_zoom(m,1.0f,0.5f,0.5f);
    CHECK(live_hub.view->live_zoom_milli==1000&&live_hub.view->live_pan_x_milli==500&&live_hub.view->live_pan_y_milli==500);
    awm_hub_close(&live_hub);
    /* Atomic N_RESTART switches active capture from Camera to Screen in one command. */
    native_capture_default(&c->capture,CAPTURE_SCREEN,0);c->capture.audio=false;c->capture.screen.display_id=0;c->use_capture=true;c->action=N_RESTART;
    CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+6000;bool switched=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->active&&v->phase==N_RUNNING&&v->frames>1&&wcscmp(v->mapping_name,live_map)!=0&&wcsstr(v->command,L"--video-source=display")){switched=true;break;}Sleep(20);}CHECK(switched);}
    /* Issue #6: Rejected N_RESTART (invalid camera ID) must preserve running session & bump restart_rejected_rev. */
    uint32_t rej_before=v->restart_rejected_rev;
    native_capture_default(&c->capture,CAPTURE_CAMERA,0);c->capture.audio=false;awm_copy(c->capture.camera.id,80,"999");c->use_capture=true;c->action=N_RESTART;
    CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+4000;bool rejected=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->restart_rejected_rev>rej_before&&v->active&&v->phase==N_RUNNING){rejected=true;break;}Sleep(20);}CHECK(rejected);}
    awm_copy(c->capture.camera.id,80,"5");
    /* Live mute toggle updates view & hub atomically. */
    native_manager_set_mute(m,true);native_manager_snapshot(m,v);CHECK(v->muted);
    native_manager_set_mute(m,false);native_manager_snapshot(m,v);CHECK(!v->muted);
    c->action=N_STOP;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,2,5000));
    /* Issue #10: N_CANCEL_OP resets pending op flags safely; N_CLEAR_LOG resets diagnostics & bumps generation. */
    uint32_t gen_before=v->log_generation;
    c->action=N_CANCEL_OP;CHECK(native_manager_send(m,c));
    c->action=N_CLEAR_LOG;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+3000;bool cleared=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->log_generation>gen_before&&v->log_entries==0&&v->diagnostics[0]==0){cleared=true;break;}Sleep(20);}CHECK(cleared);}
    /* Required microphone absence is a refusal, never a silent audio-Off fallback. */
    if(!v->microphone_installed){c->capture.audio=true;c->action=N_START;CHECK(native_manager_send(m,c));Sleep(100);CHECK(wait_state(m,v,2,5000)&&!v->active&&strstr(v->notice,"signed driver"));c->capture.audio=false;}
    /* Candidate executable existence alone is not a successful dependency validation. */
    awm_wcopy(c->settings.adb,AWM_PATH,v->settings.adb);awm_wcopy(c->settings.scrcpy,AWM_PATH,v->settings.adb);c->action=N_SETTINGS;
    CHECK(native_manager_send(m,c));Sleep(100);native_manager_snapshot(m,v);CHECK(wcsstr(v->settings.scrcpy,L"scrcpy.exe")!=NULL);
    /* N_SETTINGS must preserve concurrent scaler/pacing settings instead of clobbering them; N_SCALERS tracks save_rev & persisted_settings. */
    c->action=N_SCALERS;c->save_rev=77;c->settings=v->persisted_settings;c->settings.preview_scaler=1;c->settings.pipeline_scaler=2;c->settings.video_buffer=0;c->settings.ui_theme=2;
    CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+3000;bool saved=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->settings_save_rev==77&&v->settings_save_ok){saved=true;break;}Sleep(20);}CHECK(saved);}
    CHECK(v->persisted_settings.preview_scaler==1&&v->persisted_settings.pipeline_scaler==2&&v->persisted_settings.video_buffer==0);
    c->action=N_SETTINGS;c->save_rev=0;memset(&c->settings,0,sizeof(c->settings));awm_wcopy(c->settings.adb,AWM_PATH,v->settings.adb);awm_wcopy(c->settings.scrcpy,AWM_PATH,v->settings.scrcpy);
    CHECK(native_manager_send(m,c));Sleep(200);CHECK(wait_state(m,v,2,5000));CHECK(v->settings.preview_scaler==1&&v->settings.pipeline_scaler==2&&v->settings.video_buffer==0);
    /* N_MDNS must surface structured wireless endpoints and correlate MdnsPhone safely without false ambiguity. */
    c->action=N_MDNS;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+5000;bool saw=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->mdns.count==2&&v->mdns.items[0].pairing&&!v->mdns.items[1].pairing&&v->phone_count>=1&&strstr(v->notice,"192.168.0.132:46875")){saw=true;break;}Sleep(20);}CHECK(saw);}
    /* Issue #15: Newer scrcpy minor/patch versions (e.g. 5.2.0) must pass numeric >= 5.0.1 validation. */
    SetEnvironmentVariableW(L"AWM_TEST_SCRCPY_VER",L"scrcpy 5.2.0 FAKE TEST");
    c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+5000;bool v52=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(!v->op_discover&&strstr(v->scrcpy_version,"5.2.0")&&v->features.camera){v52=true;break;}Sleep(20);}CHECK(v52);}
    SetEnvironmentVariableW(L"AWM_TEST_SCRCPY_VER",NULL);
    /* Pairing-only N_PAIR (empty connect_address) must resolve the connect endpoint via mDNS, connect, and confirm authorization via adb devices -l. */
    SetEnvironmentVariableW(L"AWM_TEST_WIRELESS",L"1");
    memset(c,0,sizeof(*c));c->action=N_PAIR;awm_wcopy(c->address,320,L"192.168.0.132:37111");awm_wcopy(c->code,16,L"123456");
    CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+6000;bool paired=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(!v->op_pair_connect&&strstr(v->notice,"Pairing and wireless connection completed")){paired=true;break;}Sleep(20);}CHECK(paired);}
    SetEnvironmentVariableW(L"AWM_TEST_WIRELESS",NULL);
    c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+5000;bool back=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);int idx=find_device(&v->devices,"SELECTED","8");if(!v->busy&&idx>=0&&v->devices.items[idx].state==DEV_AUTHORIZED){back=true;break;}Sleep(20);}CHECK(back);}
    /* Session-isolated QR cancellation must purge queued N_QR_PAIR commands before execution. */
    native_manager_cancel_qr(m,42);
    memset(c,0,sizeof(*c));c->action=N_QR_PAIR;c->qr_session=42;awm_wcopy(c->address,320,L"studio-CANCELLED");awm_wcopy(c->code,64,L"SecretPass");
    CHECK(native_manager_send(m,c));
    Sleep(150);native_manager_snapshot(m,v);CHECK(v->qr_result_session!=42&&!v->qr_paired);
    /* Opt-in reconnect must recover when the exact same USB phone replugs with a new ADB transport_id. */
    c->device=v->devices.items[1];c->capture.kind=CAPTURE_CAMERA;c->action=N_PROBE;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,3,5000));
    native_capture_default(&c->capture,CAPTURE_CAMERA,0);awm_copy(c->capture.camera.id,80,"5");c->capture.audio=false;c->capture.reconnect=true;c->use_capture=true;c->action=N_START;
    CHECK(native_manager_send(m,c)&&wait_state(m,v,1,5000));CHECK(!strcmp(v->active_transport,"8"));
    SetEnvironmentVariableW(L"AWM_TEST_OFFLINE",L"1");c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+6000;bool retrying=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->phase==N_RECONNECTING&&!v->active){retrying=true;break;}Sleep(20);}CHECK(retrying);}
    SetEnvironmentVariableW(L"AWM_TEST_OFFLINE",NULL);SetEnvironmentVariableW(L"AWM_TEST_REPLUG",L"1");c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    CHECK(wait_state(m,v,1,8000));CHECK(!strcmp(v->active_serial,"SELECTED")&&!strcmp(v->active_transport,"9")&&v->phase==N_RUNNING);
    SetEnvironmentVariableW(L"AWM_TEST_REPLUG",NULL);c->action=N_STOP;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,2,5000));
    /* Refresh back to transport_id:8 after replug test before testing transient ADB failure. */
    c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+5000;bool back=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);int idx=find_device(&v->devices,"SELECTED","8");if(!v->busy&&idx>=0&&v->devices.items[idx].state==DEV_AUTHORIZED){c->device=v->devices.items[idx];back=true;break;}Sleep(20);}CHECK(back);}
    /* One transient periodic `adb devices -l` failure while frames are live must not kill capture. */
    wchar_t fail_marker[AWM_PATH];swprintf(fail_marker,AWM_PATH,L"%s\\adb-fail-once.tmp",dir);
    c->capture.kind=CAPTURE_CAMERA;c->action=N_PROBE;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,3,5000));
    native_capture_default(&c->capture,CAPTURE_CAMERA,0);awm_copy(c->capture.camera.id,80,"5");c->capture.audio=false;c->use_capture=true;c->action=N_START;
    CHECK(native_manager_send(m,c)&&wait_state(m,v,1,5000));
    {HANDLE mf=CreateFileW(fail_marker,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);if(mf!=INVALID_HANDLE_VALUE)CloseHandle(mf);}
    SetEnvironmentVariableW(L"AWM_TEST_ADB_FAIL_ONCE",fail_marker);
    {ULONGLONG end=GetTickCount64()+6000;bool hit=false;while(GetTickCount64()<end){if(GetFileAttributesW(fail_marker)==INVALID_FILE_ATTRIBUTES){hit=true;break;}Sleep(50);}CHECK(hit);}
    Sleep(2000);native_manager_snapshot(m,v);CHECK(v->active&&v->source_live&&v->phase==N_RUNNING);
    SetEnvironmentVariableW(L"AWM_TEST_ADB_FAIL_ONCE",NULL);DeleteFileW(fail_marker);
    c->action=N_STOP;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,2,5000));
    /* Opt-in wireless reconnect must issue `adb connect <selected.serial>` and recover the same endpoint. */
    wchar_t drop_marker[AWM_PATH];swprintf(drop_marker,AWM_PATH,L"%s\\wireless-drop.tmp",dir);
    SetEnvironmentVariableW(L"AWM_TEST_WIRELESS",L"1");SetEnvironmentVariableW(L"AWM_TEST_WIRELESS_DROPPED",drop_marker);
    c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+5000;bool saw=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);int idx=find_device(&v->devices,"192.168.0.132:46875","12");if(!v->busy&&idx>=0&&v->devices.items[idx].state==DEV_AUTHORIZED){c->device=v->devices.items[idx];saw=true;break;}Sleep(20);}CHECK(saw);}
    CHECK(c->device.transport==TRANSPORT_WIRELESS);
    c->capture.kind=CAPTURE_CAMERA;c->action=N_PROBE;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,3,5000));
    native_capture_default(&c->capture,CAPTURE_CAMERA,0);awm_copy(c->capture.camera.id,80,"5");c->capture.audio=false;c->capture.reconnect=true;c->use_capture=true;c->action=N_START;
    CHECK(native_manager_send(m,c)&&wait_state(m,v,1,5000));CHECK(!strcmp(v->active_serial,"192.168.0.132:46875"));
    {HANDLE mf=CreateFileW(drop_marker,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);if(mf!=INVALID_HANDLE_VALUE)CloseHandle(mf);}
    c->action=N_REFRESH;CHECK(native_manager_send(m,c));
    {ULONGLONG end=GetTickCount64()+6000;bool retrying=false;while(GetTickCount64()<end){native_manager_snapshot(m,v);if(v->phase==N_RECONNECTING&&!v->active){retrying=true;break;}Sleep(20);}CHECK(retrying);}
    CHECK(wait_state(m,v,1,8000));
    CHECK(GetFileAttributesW(drop_marker)==INVALID_FILE_ATTRIBUTES&&!strcmp(v->active_serial,"192.168.0.132:46875")&&v->phase==N_RUNNING);
    SetEnvironmentVariableW(L"AWM_TEST_WIRELESS_DROPPED",NULL);SetEnvironmentVariableW(L"AWM_TEST_WIRELESS",NULL);DeleteFileW(drop_marker);
    c->action=N_STOP;CHECK(native_manager_send(m,c));CHECK(wait_state(m,v,2,5000));
    native_manager_destroy(m);
    /* Remove only explicitly created files; no recursive path deletion. */
    for(int i=0;i<4;i++){swprintf(p,AWM_PATH,L"%s\\%s",dir,files[i]);DeleteFileW(p);}DeleteFileW(settings);RemoveDirectoryW(dir);
    printf("SIMULATED integration: %d checks, %d failures. Safe Unicode subprocesses, single-pass dual-source probe, live transform, atomic restart, structured mDNS + pair-connect, USB replug reconnect, transient ADB tolerance, wireless ADB reconnect. No physical delivery assertion.\n",checks,failed);
    free(v);free(c);CoUninitialize();platform_shutdown();return failed?1:0;
}
