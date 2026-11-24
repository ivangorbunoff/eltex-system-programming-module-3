#ifndef UI_H
#define UI_H

void ui_show_usage(const char* program_name);
void ui_show_error(const char* message);
void ui_show_system_error(const char* message);
void ui_show_chat_started(const char* participant_name);
void ui_show_participant_joined(const char* participant_name);
void ui_show_message(const char* participant_name, const char* text);
void ui_show_participant_left(const char* participant_name);

#endif
