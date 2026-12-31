#pragma once
enum { TB_NET=-20, TB_DNS=-21, TB_TLS=-22, TB_TIMEOUT=-23, TB_CONNECT=-24, TB_RESPONSE=-25, TB_REJECTED=-26 };
static inline const char *tb_reason(int rc){
 switch(rc){case TB_NET:return "network_io";case TB_DNS:return "dns";case TB_TLS:return "tls";case TB_TIMEOUT:return "timeout";case TB_CONNECT:return "connect";case TB_RESPONSE:return "response";case TB_REJECTED:return "provider_rejected";case -1:return "invalid_request_or_response";default:return "http";}
}
static inline const char *tb_message(int rc){
 switch(rc){
 case 401:return "HTTP 401: TorBox key invalid or expired";
 case 403:return "HTTP 403: TorBox plan or permissions do not allow this action";
 case 429:return "HTTP 429: TorBox rate limit, wait before retrying";
 case 400:return "HTTP 400: TorBox rejected link or parameters";
 case 404:return "HTTP 404: TorBox item not found";
 case 503:return "HTTP 503: TorBox service unavailable";
 case TB_DNS:return "Network/DNS error";
 case TB_TLS:return "TLS handshake or certificate error";
 case TB_TIMEOUT:return "Network timeout";
 case TB_CONNECT:return "Could not connect to TorBox";
 case TB_NET:return "Network I/O error";
 case TB_RESPONSE:return "Unexpected response or invalid JSON";
 case TB_REJECTED:return "TorBox rejected the request";
 case -1:return "Invalid request or unexpected response";
 default:return "TorBox HTTP error";
 }
}
