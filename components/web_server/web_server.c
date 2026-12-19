#include "web_server.h"

#include "esp_http_server.h"
#include "esp_log.h"

static const char *TAG = "WEB_SERVER";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[]   asm("_binary_index_html_end");


static esp_err_t root_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");

    return httpd_resp_send(
        req,
        index_html_start,
        index_html_end - index_html_start
    );
}


void web_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    config.keep_alive_enable = true;

    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) == ESP_OK)
    {
        httpd_uri_t root = {
            .uri      = "/",
            .method   = HTTP_GET,
            .handler  = root_handler,
            .user_ctx = NULL
        };

        httpd_register_uri_handler(server, &root);

        ESP_LOGI(TAG, "Servidor web iniciado");
    }
    else
    {
        ESP_LOGE(TAG, "Error al iniciar servidor web");
    }
}