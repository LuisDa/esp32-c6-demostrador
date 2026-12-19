//#include "sdkconfig.h"
#define LOG_LOCAL_LEVEL ESP_LOG_INFO
#include "esp_log.h"
#include "esp_err.h"

#include "bluetooth.h"

/*
#ifndef CONFIG_LOG_MAXIMUM_LEVEL
#error CONFIG_LOG_MAXIMUM_LEVEL NO ESTA DEFINIDO
#endif
*/


#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "nvs_flash.h"

#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"

#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

#define MESSAGE_SIZE 64

static const char *TAG = "BLE";

/* ============================================================
 * UUIDs
 * ============================================================ */

static const ble_uuid128_t service_uuid =
    BLE_UUID128_INIT(
        0xf0, 0xde, 0xbc, 0x9a,
        0x78, 0x56,
        0x34, 0x12,
        0x78, 0x56,
        0x34, 0x12,
        0x78, 0x56,
        0x34, 0x12
    );


static const ble_uuid128_t characteristic_uuid =
    BLE_UUID128_INIT(
        0xf1, 0xde, 0xbc, 0x9a,
        0x78, 0x56,
        0x34, 0x12,
        0x78, 0x56,
        0x34, 0x12,
        0x78, 0x56,
        0x34, 0x12
    );


static char characteristic_value[MESSAGE_SIZE] =
    "Hola desde ESP32-C6";

static QueueHandle_t message_queue;

/* ============================================================
 * CALLBACK GATT
 * ============================================================ */
static int characteristic_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg);

/* ============================================================
 * TABLA GATT
 * ============================================================ */

static const struct ble_gatt_svc_def gatt_services[] =
{
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,

        .uuid = &service_uuid.u,

        .characteristics =
            (struct ble_gatt_chr_def[])
            {
                {
                    .uuid = &characteristic_uuid.u,

                    .access_cb =
                        characteristic_access,

                    .flags =
                        BLE_GATT_CHR_F_READ |
                        BLE_GATT_CHR_F_WRITE,
                },

                {
                    0
                }
            }
    },

    {
        0
    }
};

/* Declaración de funciones */
static int gap_event( struct ble_gap_event *event, void *arg);


/* ============================================================
 * ADVERTISING
 * ============================================================ */

static void start_advertising(void);

/* ============================================================
 * EVENTOS GAP
 * ============================================================ */

static int gap_event(struct ble_gap_event *event, void *arg);

/* ============================================================
 * BLE SYNC
 * ============================================================ */

static void ble_on_sync(void);

/* ============================================================
 * HOST NIMBLE
 * ============================================================ */

static void nimble_host_task(void *param);

/* ============================================================
 * ADVERTISING
 * ============================================================ */

 
static void start_advertising(void)
{
    struct ble_gap_adv_params adv_params;
    struct ble_hs_adv_fields fields;

    memset(
        &fields,
        0,
        sizeof(fields)
    );

  

    const char *name = "ESP32C6-BLE";

    fields.name =
        (uint8_t *)name;

    fields.name_len =
        strlen(name);

    fields.name_is_complete = 1;


    ble_gap_adv_set_fields(
        &fields
    );


    memset(
        &adv_params,
        0,
        sizeof(adv_params)
    );

    adv_params.conn_mode =
        BLE_GAP_CONN_MODE_UND;

    adv_params.disc_mode =
        BLE_GAP_DISC_MODE_GEN;


    int rc =
        ble_gap_adv_start(
            BLE_OWN_ADDR_PUBLIC,
            NULL,
            BLE_HS_FOREVER,
            &adv_params,
            gap_event,
            NULL
        );


    if (rc == 0)
    {
        ESP_LOGI(
            TAG,
            "Advertising iniciado"
        );
    }
    else
    {
        ESP_LOGE(
            TAG,
            "Error advertising: %d",
            rc
        );
    }
}

/* ============================================================
 * CALLBACK GATT
 * ============================================================ */

static int characteristic_access(
    uint16_t conn_handle,
    uint16_t attr_handle,
    struct ble_gatt_access_ctxt *ctxt,
    void *arg)
{
    /*
     * READ
     */

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR)
    {
        ESP_LOGI(TAG, "READ");

        os_mbuf_append(
            ctxt->om,
            characteristic_value,
            strlen(characteristic_value)
        );

        return 0;
    }


    /*
     * WRITE
     */

    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR)
    {
        uint16_t length;

        length = OS_MBUF_PKTLEN(ctxt->om);

        if (length >= MESSAGE_SIZE)
        {
            length = MESSAGE_SIZE - 1;
        }

        os_mbuf_copydata(
            ctxt->om,
            0,
            length,
            characteristic_value
        );

        characteristic_value[length] = '\0';


        ESP_LOGI(
            TAG,
            "WRITE: %s",
            characteristic_value
        );


        /*
         * Enviar el mensaje a FreeRTOS.
         */

        xQueueSend(
            message_queue,
            characteristic_value,
            0
        );

        return 0;
    }


    return BLE_ATT_ERR_UNLIKELY;
}


/* ============================================================
 * EVENTOS GAP
 * ============================================================ */

static int gap_event(
    struct ble_gap_event *event,
    void *arg)
{
    switch (event->type)
    {
        case BLE_GAP_EVENT_CONNECT:

            if (event->connect.status == 0)
            {
                ESP_LOGI(
                    TAG,
                    "Cliente conectado"
                );
            }
            else
            {
                ESP_LOGI(
                    TAG,
                    "Error de conexión"
                );

                start_advertising();
            }

            return 0;


        case BLE_GAP_EVENT_DISCONNECT:

            ESP_LOGI(
                TAG,
                "Cliente desconectado"
            );

            start_advertising();

            return 0;


        default:

            return 0;
    }
}

/* ============================================================
 * BLE SYNC
 * ============================================================ */

static void ble_on_sync(void)
{
    ESP_LOGI(
        TAG,
        "BLE listo"
    );

    start_advertising();
}


/* ============================================================
 * HOST NIMBLE
 * ============================================================ */

static void nimble_host_task(void *param)
{
    ESP_LOGI(
        TAG,
        "NimBLE host iniciado"
    );

    nimble_port_run();

    nimble_port_freertos_deinit();
}

/* ============================================================
 * BT INIT
 * ============================================================ */
void bluetooth_init(QueueHandle_t queue)
{
    message_queue = queue;

        /* --------------------------------------------------------
     * NIMBLE
     * -------------------------------------------------------- */

    ESP_ERROR_CHECK(
        nimble_port_init()
    );


    /* --------------------------------------------------------
     * GAP / GATT
     * -------------------------------------------------------- */

    ble_svc_gap_init();

    ble_svc_gatt_init();


    ble_svc_gap_device_name_set(
        "ESP32C6-BLE"
    );


    /* --------------------------------------------------------
     * REGISTRAR SERVICIOS
     * -------------------------------------------------------- */

    ESP_ERROR_CHECK(
        ble_gatts_count_cfg(
            gatt_services
        )
    );

    ESP_ERROR_CHECK(
        ble_gatts_add_svcs(
            gatt_services
        )
    );


    /* --------------------------------------------------------
     * CALLBACK BLE
     * -------------------------------------------------------- */

    ble_hs_cfg.sync_cb =
        ble_on_sync;


    /* --------------------------------------------------------
     * HOST NIMBLE
     * -------------------------------------------------------- */

    nimble_port_freertos_init(
        nimble_host_task
    );
}
