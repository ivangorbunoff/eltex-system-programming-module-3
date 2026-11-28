#ifndef UI_H
#define UI_H

void ui_show_client_usage(const char* program_name);
void ui_show_server_usage(const char* program_name);
void ui_show_error(const char* message);
void ui_show_system_error(const char* message);
void ui_show_server_started(int port);
void ui_show_participant_joined(const char* participant_name);
void ui_show_chat_message(const char* message);
void ui_show_participant_left(const char* participant_name);
void ui_show_server_disconnected(void);
void ui_show_client_started(
    const char* participant_name,
    const char* server_address,
    int port
);
void ui_show_file_sending(const char* file_name);
void ui_show_file_sent(const char* file_name);
void ui_show_file_receiving(const char* sender_name, const char* file_path);
void ui_show_file_received(const char* file_path);

#endif
