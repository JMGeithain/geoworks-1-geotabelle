#ifndef GEOS1_APP_EDIT_H
#define GEOS1_APP_EDIT_H
#include "app.h"

int app_command(AppState *app, unsigned short command);
int app_snapshot(AppState *app);
void app_release_undo(AppState *app);
void app_release_edit(AppState *app);

#endif
