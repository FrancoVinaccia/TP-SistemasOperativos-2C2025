#ifndef OPERACIONES_H_
#define OPERACIONES_H_

int create_file_tag(char*, char*);
int truncate_op(char*, char*, int);
int agrandar_file_tag(t_tag*, int, int, int);
void agregar_bloques(t_config*, int);
int achicar_file_tag( t_tag*,int, int, int);
int flush_page(char*, char*, int, char*, int);
void eliminar_bloques(t_config*, char**, int);
int tag(char*,char*,char*);
int commit(char*,char*);
int delete(char*,char*);

t_file* buscar_file(char*);
t_tag* buscar_tag(t_list*, char*);
void liberar_tag(t_file*,t_tag*);

#endif //OPERACIONES_H_