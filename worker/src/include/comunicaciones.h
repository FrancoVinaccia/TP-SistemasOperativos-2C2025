#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

void enviar_handshake_master(int);
void enviar_file_tag_storage(char*, char*, op_code);
void enviar_truncate(char*, char*, int);
void enviar_tag(char*, char*, char*);
void enviar_query(uint32_t, op_code);

t_query* recibir_query(int);
t_query* deserializar_query(t_buffer*);

#endif //COMUNICACIONES_H_