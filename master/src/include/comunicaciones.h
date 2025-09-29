#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

t_handshake_query* recibir_handshake_query(int);
t_handshake_query* deserializar_handshake_query(t_buffer*);
int recibir_id_worker(int socket);

#endif /* COMUNICACIONES_H_ */