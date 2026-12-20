#include "pocketos/app.h"

bool fetch_and_store(PocketOSAppContext& app, const char* url) {
    char response[256] = {};
    const int status = app.http_get(url, response, sizeof(response));
    return status >= 200 && status < 300 &&
           app.write_file("response.txt", response, sizeof(response));
}
