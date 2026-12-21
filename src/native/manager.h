#ifndef AWM_NATIVE_MANAGER_H
#define AWM_NATIVE_MANAGER_H
#include "settings.h"
#include "frame_hub.h"
#include "../audio.h"
#define NATIVE_UPDATE (WM_APP+12)
#define AWM_MDNS_MAX 16
typedef struct MdnsService { char name[128],address[128]; bool pairing; } MdnsService;
typedef struct MdnsList { MdnsService items[AWM_MDNS_MAX]; int count; } MdnsList;
typedef struct MdnsPhone {
    char name[128],instance_id[128],host[128],pair_address[128],connect_address[128];
    bool has_pair,has_connect,connect_ambiguous,already_connected;
} MdnsPhone;
typedef enum { N_IDLE,N_STARTING,N_RUNNING,N_STOPPING,N_RECONNECTING,N_ERROR } NativePhase;
typedef enum {
    N_REFRESH,N_PROBE,N_START,N_STOP,N_CANCEL_OP,N_SETTINGS,N_PAIR,N_QR_PAIR,N_CONNECT,N_DISCONNECT,
    N_MDNS,N_MDNS_QUIET,N_REGISTER,N_INSTALL_CAMERA,N_PROFILE,N_SCALERS,N_LIVE_SCALER,N_LIVE_TRANSFORM,N_RESTART,N_CLEAR_LOG
} NativeAction;
typedef struct NativeCommand {NativeAction action;Device device;Profile profile;NativeCaptureProfile capture;bool use_capture;NativeSettings settings;wchar_t address[320],connect_address[320],code[64];LONG epoch;uint32_t save_rev,qr_session;} NativeCommand;
typedef struct NativeView {
    NativeSettings settings,persisted_settings;DeviceList devices;Capabilities capabilities;ToolFeatures features;
    DisplayList displays;MdnsList mdns;MdnsPhone phones[AWM_MDNS_MAX];int phone_count;
    CaptureKind capabilities_kind,active_kind;NativePhase phase;NativeCaptureProfile active_profile;
    bool capabilities_camera_ok,capabilities_screen_ok;
    char capabilities_transport[32],capabilities_version[256],capture_version[256];
    wchar_t mapping_name[200],capture_client[AWM_PATH];
    char capabilities_serial[256],active_serial[256],active_transport[32],adb_version[256],scrcpy_version[256];
    char notice[2048],diagnostics[AWM_TEXT],camera_status[512],mic_status[512],output_status[512];
    wchar_t camera_name[256],microphone_name[256],microphone_id[1024],command[32768];
    bool busy,active,camera_registered,microphone_installed,receiver_checked,muted;
    bool op_session,op_probe,op_discover,op_pair_connect,op_deps,op_install;
    float peak;uint32_t width,height;uint64_t frames,audio_samples;
    bool outputs_checked,source_live,microphone_forwarding;
    bool profile_saved,settings_writable,settings_save_ok;
    uint64_t content_age_ms,camera_requests,repeated_samples,decode_us_mean,convert_us_mean,decode_us_last,convert_us_last,playout_delay_us;
    uint32_t video_epoch,request_width,request_height,request_format,probe_revision,restart_rejected_rev,log_generation,log_entries,settings_save_rev,qr_result_session;
    long decode_hw,active_camera_clients;int adb_protocol;
    bool qr_paired,qr_failed;char qr_status[256];
} NativeView;
typedef struct NativeManager NativeManager;
NativeManager *native_manager_create(HWND window);
/* Explicit injection for isolated fake-process tests; never used by the UI. */
NativeManager *native_manager_create_at(HWND window,const wchar_t *settings,const wchar_t *components);
void native_manager_destroy(NativeManager *m);
void native_manager_begin_close(NativeManager *m);
bool native_manager_closed(NativeManager *m);
bool native_manager_send(NativeManager *m,const NativeCommand *c);
void native_manager_cancel_qr(NativeManager *m,uint32_t session_id);
void native_manager_snapshot(NativeManager *m,NativeView *view);
void native_manager_set_zoom(NativeManager *m,float zoom,float pan_x,float pan_y);
void native_manager_set_mute(NativeManager *m,bool muted);
uint64_t native_manager_revision(NativeManager *m);
#endif
