#ifndef WL82_STUB_WIFI_CONNECT_H
#define WL82_STUB_WIFI_CONNECT_H

#define WIFI_STA_NETWORK_STACK_DHCP_SUCC 4

int wifi_on(void);
int wifi_off(void);
int wifi_enter_sta_mode(char *ssid, char *pwd);
int wifi_enter_ap_mode(char *ssid, char *pwd);
int wifi_get_sta_connect_state(void);
int wifi_get_rssi(void);

#endif
