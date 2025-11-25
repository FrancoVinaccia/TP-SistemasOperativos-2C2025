#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

void enviar_handshake_master(int);
void enviar_file_tag_storage(char*, char*, op_code);
void enviar_truncate(char*, char*, int);
void enviar_tag(char*, char*, char*);
void enviar_query(uint32_t, op_code);
void enviar_query_interrupt(uint32_t, int);
void enviar_lectura_master(uint32_t, char*, char*, char*);
void pedir_pagina_storage(char*, char*, int);
void enviar_pagina_storage(char*, char*, int, char*);

t_query* recibir_query(int);
t_query* deserializar_query(t_buffer*);

#endif //COMUNICACIONES_H_