idf_component_register(SRCS "src/epever_client.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES freertos esp_http_client
                       PRIV_REQUIRES esp_wifi esp_netif esp_event esp_timer heap)
