/**
 ****************************************************************************************************
 * @file        ui_popup.h
 * @brief       久坐提醒弹窗
 ****************************************************************************************************
 */

#ifndef __UI_POPUP_H
#define __UI_POPUP_H

#include <stdbool.h>

void ui_popup_open(const char *title, const char *line1, const char *line2);
void ui_popup_close(void);
bool ui_popup_is_open(void);

#endif
