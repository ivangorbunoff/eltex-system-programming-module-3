#ifndef UI_H
#define UI_H

#include "capture.h"

void ui_show_usage(const char* program_name);
void ui_show_error(const char* message);
void ui_show_system_error(const char* message);
void ui_show_capture_started(const char* interface_name, CaptureFilter filter, uint16_t filter_port);
void ui_show_segment(const CapturedSegment* segment);

#endif
