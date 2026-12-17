// Shows the match over Bluetooth, so a laptop can watch without joining the
// chips' Wi-Fi. Anyone nearby can watch; nobody can change anything.
// The laptop's side is tools/bluetooth.py.
#pragma once
#include <esp32-hal-bt-mem.h>  // without this, Arduino gives Bluetooth's memory away
#include <host/ble_hs.h>
#include <host/util/util.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>

namespace air {

// 43463038-6368-6970-2d66-6f6f7462616c spells "CF08chip-footbal". The moments end in 01.
#define CF_UUID(last) BLE_UUID128_INIT(last, 0x61, 0x62, 0x74, 0x6f, 0x6f, 0x66, 0x2d, 0x70, 0x69, 0x68, 0x63, 0x38, 0x30, 0x46, 0x43)
static const ble_uuid128_t SERVICE = CF_UUID(0x6c), MOMENT = CF_UUID(0x01);

static uint16_t moment;
static volatile int watchers;
static volatile int watcher[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];  // connection number + 1, or 0
static uint8_t address;

static void invite();

static int onConnection(ble_gap_event* e, void*) {
  auto swap = [](int from, int to) {
    for (volatile int& w : watcher)
      if (w == from) {
        w = to;
        watchers = watchers + (to ? 1 : -1);
        return;
      }
  };
  if (e->type == BLE_GAP_EVENT_CONNECT && e->connect.status == 0) swap(0, e->connect.conn_handle + 1);
  if (e->type == BLE_GAP_EVENT_DISCONNECT) swap(e->disconnect.conn.conn_handle + 1, 0);
  if (e->type == BLE_GAP_EVENT_CONNECT || e->type == BLE_GAP_EVENT_DISCONNECT || e->type == BLE_GAP_EVENT_ADV_COMPLETE) invite();
  return 0;
}

// "Here I am", about three times a second.
static void invite() {
  ble_hs_adv_fields f = {}, name = {};
  f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  f.uuids128 = &SERVICE, f.num_uuids128 = 1, f.uuids128_is_complete = 1;
  ble_gap_adv_set_fields(&f);
  name.name = (const uint8_t*)"ChipFootball", name.name_len = 12, name.name_is_complete = 1;
  ble_gap_adv_rsp_set_fields(&name);
  ble_gap_adv_params p = {};
  p.conn_mode = BLE_GAP_CONN_MODE_UND, p.disc_mode = BLE_GAP_DISC_MODE_GEN;
  p.itvl_min = BLE_GAP_ADV_ITVL_MS(300), p.itvl_max = BLE_GAP_ADV_ITVL_MS(350);
  ble_gap_adv_start(address, nullptr, BLE_HS_FOREVER, &p, onConnection, nullptr);
}

static int nothingToRead(uint16_t, uint16_t, ble_gatt_access_ctxt*, void*) { return BLE_ATT_ERR_READ_NOT_PERMITTED; }

static void begin() {
  if (nimble_port_init() != ESP_OK) {
    Serial.println("I,no Bluetooth");
    return;
  }
  static ble_gatt_chr_def parts[2] = {};
  parts[0].uuid = &MOMENT.u, parts[0].access_cb = nothingToRead;
  parts[0].flags = BLE_GATT_CHR_F_NOTIFY, parts[0].val_handle = &moment;
  static ble_gatt_svc_def services[2] = {};
  services[0].type = BLE_GATT_SVC_TYPE_PRIMARY, services[0].uuid = &SERVICE.u, services[0].characteristics = parts;
  ble_svc_gap_init();
  ble_svc_gatt_init();
  ble_gatts_count_cfg(services);
  ble_gatts_add_svcs(services);
  ble_svc_gap_device_name_set("ChipFootball");
  ble_hs_cfg.sync_cb = [] {
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &address);
    invite();
  };
  nimble_port_freertos_init([](void*) {
    nimble_port_run();
    nimble_port_freertos_deinit();
  });
}

// To everyone who is watching. Costs nothing when nobody is.
static void send(const void* data, size_t size) {
  for (int w : watcher)
    if (w)
      if (os_mbuf* m = ble_hs_mbuf_from_flat(data, size)) ble_gatts_notify_custom(w - 1, moment, m);
}

}  // namespace air
