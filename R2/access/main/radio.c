#include "akl_board.h"
#include <stdatomic.h>
#include <string.h>
#include "esp_random.h"
#include "host/ble_hs.h"
#include "host/ble_hs_mbuf.h"
#include "host/ble_sm.h"
#include "host/ble_l2cap.h"
#include "host/ble_store.h"
#include "host/ble_att.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

// 9f7b00NN-6b4e-4c8f-a4e8-9a1b2c3d4e5f, distinct from R1.
#define UUID(n) BLE_UUID128_INIT(0x5f,0x4e,0x3d,0x2c,0x1b,0x9a,0xe8,0xa4,0x8f,0x4c,0x4e,0x6b,n,0,0x7b,0x9f)
static const ble_uuid128_t service=UUID(0),info=UUID(1);
enum { WORKSHOP_PSM=0x81, FRAME_MAX=182 };
static atomic_uint conn=BLE_HS_CONN_HANDLE_NONE,epoch=0;
static atomic_bool opened=false,tx_pending=false;
static struct ble_l2cap_chan *channel; /* NimBLE host thread only */
static struct ble_npl_event send_event;
static struct {uint32_t lease;uint8_t frame[FRAME_MAX];uint16_t len;} tx;
static uint8_t address;
static int on_gap(struct ble_gap_event *event,void *arg);
void ble_store_config_init(void);
static bool known_peer(uint16_t handle) {
    struct ble_gap_conn_desc d;
    ble_addr_t peers[CONFIG_BT_NIMBLE_MAX_BONDS];
    int count=0;
    if(ble_gap_conn_find(handle,&d) ||
       ble_store_util_bonded_peers(peers,&count,CONFIG_BT_NIMBLE_MAX_BONDS))return false;
    for(int i=0;i<count;i++)if(!ble_addr_cmp(&peers[i],&d.peer_id_addr))return true;
    return false;
}
static bool secure(uint16_t h) {
    struct ble_gap_conn_desc d;
    return ble_gap_conn_find(h,&d)==0 && d.sec_state.encrypted && d.sec_state.authenticated &&
           d.sec_state.bonded && d.sec_state.key_size==16;
}
bool radio_current(uint32_t lease) {
    unsigned h=atomic_load(&conn);
    return h!=BLE_HS_CONN_HANDLE_NONE && lease==atomic_load(&epoch) && atomic_load(&opened) && secure(h);
}
void radio_close(uint32_t lease) {
    if(lease==atomic_load(&epoch))ble_gap_terminate(atomic_load(&conn),BLE_ERR_REM_USER_CONN_TERM);
}
static int discover(uint16_t h,uint16_t attr,struct ble_gatt_access_ctxt *c,void *arg) {
    (void)attr;(void)arg;
    const uint8_t record[]={1,WORKSHOP_PSM,0};
    if(c->op!=BLE_GATT_ACCESS_OP_READ_CHR || !secure(h))return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
    return os_mbuf_append(c->om,record,sizeof(record))?BLE_ATT_ERR_INSUFFICIENT_RES:0;
}
static const struct ble_gatt_chr_def chars[]={
    {.uuid=&info.u,.access_cb=discover,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_READ_ENC|BLE_GATT_CHR_F_READ_AUTHEN},{0}};
static const struct ble_gatt_svc_def services[]={{.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&service.u,.characteristics=chars},{0}};
static int arm(struct ble_l2cap_chan *ch){
    struct os_mbuf *m=ble_hs_mbuf_from_flat(NULL,0);
    return m?ble_l2cap_recv_ready(ch,m):BLE_HS_ENOMEM;
}
static int coc(struct ble_l2cap_event *e,void *arg){
    (void)arg;
    switch(e->type){
    case BLE_L2CAP_EVENT_COC_ACCEPT:
        if(channel || !secure(e->accept.conn_handle) || e->accept.peer_sdu_size<FRAME_MAX)return BLE_HS_EAUTHEN;
        return arm(e->accept.chan);
    case BLE_L2CAP_EVENT_COC_CONNECTED:
        if(!e->connect.status){channel=e->connect.chan;atomic_fetch_add(&epoch,1);atomic_store(&opened,true);}
        break;
    case BLE_L2CAP_EVENT_COC_DISCONNECTED:
        if(channel==e->disconnect.chan){channel=NULL;atomic_store(&opened,false);atomic_fetch_add(&epoch,1);}
        break;
    case BLE_L2CAP_EVENT_COC_DATA_RECEIVED: {
        struct os_mbuf *m=e->receive.sdu_rx;uint8_t frame[FRAME_MAX];uint16_t len=0;
        unsigned lease=atomic_load(&epoch);
        bool ok=channel==e->receive.chan && radio_current(lease) && !ble_hs_mbuf_to_flat(m,frame,sizeof(frame),&len) &&
                len>=4 && frame[0]==0 && frame[1]==len-2 && board_queue(lease,frame+2,len-2);
        os_mbuf_free_chain(m);
        if(!ok || arm(e->receive.chan))ble_l2cap_disconnect(e->receive.chan);
        break;
    }}
    return 0;
}
static void transmit(struct ble_npl_event *e){
    (void)e;
    if(channel && radio_current(tx.lease)){
        struct os_mbuf *m=ble_hs_mbuf_from_flat(tx.frame,tx.len);
        int rc=m?ble_l2cap_send(channel,m):BLE_HS_ENOMEM;
        if(rc && rc!=BLE_HS_ESTALLED){
            if(m && (rc==BLE_HS_EBUSY || rc==BLE_HS_EBADDATA))os_mbuf_free_chain(m);
            radio_close(tx.lease);
        }
    }
    atomic_store(&tx_pending,false);
}
void radio_send(uint32_t lease,const uint8_t *reply,size_t size){
    if(size>180 || !radio_current(lease))return;
    if(atomic_exchange(&tx_pending,true)){radio_close(lease);return;}
    tx.lease=lease;tx.len=size+2;tx.frame[0]=0;tx.frame[1]=(uint8_t)size;memcpy(tx.frame+2,reply,size);
    ble_npl_eventq_put(nimble_port_get_dflt_eventq(),&send_event);
}
static void advertise(void) {
    struct ble_hs_adv_fields fields={.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128=(ble_uuid128_t*)&service,.num_uuids128=1,.uuids128_is_complete=1};
    struct ble_gap_adv_params p={.conn_mode=BLE_GAP_CONN_MODE_UND,.disc_mode=BLE_GAP_DISC_MODE_GEN};
    if(ble_hs_id_infer_auto(0,&address)==0 && ble_gap_adv_set_fields(&fields)==0) {
        const char *name="AutoKey R2";struct ble_hs_adv_fields scan={.name=(uint8_t*)name,.name_len=10,.name_is_complete=1};
        ble_gap_adv_rsp_set_fields(&scan);
        ble_gap_adv_start(address,NULL,BLE_HS_FOREVER,&p,on_gap,NULL);
    }
}
static int on_gap(struct ble_gap_event *e,void *arg) {
    (void)arg;
    switch(e->type) {
    case BLE_GAP_EVENT_CONNECT:
        if(e->connect.status){advertise();break;}
        atomic_fetch_add(&epoch,1);atomic_store(&conn,e->connect.conn_handle);atomic_store(&opened,false);
        // Android starts first-time bonding once service discovery completes.
        // A known phone may reconnect without issuing a new createBond().
        if(known_peer(e->connect.conn_handle))ble_gap_security_initiate(e->connect.conn_handle);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        atomic_store(&opened,false);atomic_store(&conn,BLE_HS_CONN_HANDLE_NONE);
        board_clear_ble();advertise();break;
    case BLE_GAP_EVENT_PASSKEY_ACTION: {
        if(!radio_pairing_open() || e->passkey.params.action!=BLE_SM_IOACT_DISP){radio_close(atomic_load(&epoch));break;}
        uint32_t n;do{n=esp_random();}while(n>=4294000000u);
        struct ble_sm_io io={.action=BLE_SM_IOACT_DISP,.passkey=n%1000000};
        if(!board_show_ble(io.passkey) || ble_sm_inject_io(e->passkey.conn_handle,&io))radio_close(atomic_load(&epoch));
        break;
    }
    case BLE_GAP_EVENT_ENC_CHANGE:
        board_clear_ble();
        if(e->enc_change.status)radio_close(atomic_load(&epoch));
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:return BLE_GAP_REPEAT_PAIRING_IGNORE;
    case BLE_GAP_EVENT_ADV_COMPLETE:advertise();break;
    }
    return 0;
}
static void sync_host(void){if(!ble_l2cap_create_server(WORKSHOP_PSM,FRAME_MAX,coc,NULL))advertise();}
static void reset(int reason){(void)reason;channel=NULL;atomic_store(&conn,BLE_HS_CONN_HANDLE_NONE);atomic_store(&opened,false);atomic_fetch_add(&epoch,1);}
static void host_task(void *arg){(void)arg;nimble_port_run();nimble_port_freertos_deinit();}
bool radio_start(void) {
    if(nimble_port_init()!=0)return false;
    ble_npl_event_init(&send_event,transmit,NULL);
    ble_hs_cfg.sync_cb=sync_host;ble_hs_cfg.reset_cb=reset;
    ble_hs_cfg.sm_io_cap=BLE_HS_IO_DISPLAY_ONLY;ble_hs_cfg.sm_mitm=1;ble_hs_cfg.sm_bonding=1;
    ble_hs_cfg.sm_sc=1;ble_hs_cfg.sm_sc_only=1;ble_hs_cfg.sm_sec_lvl=4;
    ble_hs_cfg.sm_our_key_dist=ble_hs_cfg.sm_their_key_dist=BLE_SM_PAIR_KEY_DIST_ENC|BLE_SM_PAIR_KEY_DIST_ID;
    ble_store_config_init();ble_svc_gap_init();ble_svc_gatt_init();ble_svc_gap_device_name_set("AutoKey R2");
    if(ble_gatts_count_cfg(services) || ble_gatts_add_svcs(services))return false;
    nimble_port_freertos_init(host_task);return true;
}
