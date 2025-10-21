#ifndef OPERACIONES_H_
#define OPERACIONES_H_

int create_file_tag(char*, char*);
int truncate(char*, char*, int);
int agrandar_file_tag(t_tag*, int, int, int);
void agregar_bloques(t_config*, int);
int achicar_file_tag(char*, t_tag*, int, int);
void eliminar_bloques(t_config*, char**, int);
t_file* buscar_file(char*);
t_tag* buscar_tag(t_list*, char*);

#endif //OPERACIONES_H_