/*
	PROYECTO SISTEMAS OPERATIVOS - Simulador de sistema de ficheros tipo ext

	Diego Cebrián García y Cristina Angulo

	Lee particion.bin entero en un array de bytes y procesa los comandos:
	info, bytemaps, dir, rename, imprimir, remove, copy, salir

	Bloques de la particion: 0 superbloque, 1 bytemaps, 2 inodos, 3 directorio,
	4-99 datos. Los inodos guardan el numero absoluto de bloque (bloques[n]).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cabeceras.h"

#define FICHERO "particion.bin"
#define TAM_PARTICION ((MAX_BLOQUES_PARTICION) * SIZE_BLOQUE)	// en cabeceras.h no lleva parentesis

char* leeLineaDinamica(FILE *f);
int  cargarParticion(char* particion);
void guardarParticion(char* particion);
void pasarAMinusculas(char* cadena);
int  comandoValido(char* orden, int nargs);
int  buscaFich(EXT_ENTRADA_DIR* directorio, char* nombre);
void info(EXT_SIMPLE_SUPERBLOCK* sb);
void bytemaps(EXT_BYTE_MAPS* mapas);
void dir(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos);
void renombrar(EXT_ENTRADA_DIR* directorio, char* antiguo, char* nuevo);
void imprimir(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_DATOS* bloques, char* nombre);
void borrar(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_BYTE_MAPS* mapas,
            EXT_SIMPLE_SUPERBLOCK* sb, char* nombre);
void copiar(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_BYTE_MAPS* mapas,
            EXT_SIMPLE_SUPERBLOCK* sb, EXT_DATOS* bloques, char* origen, char* destino);

int main(){

	char* particion = (char*) malloc(TAM_PARTICION);
	if (particion == NULL){
		printf("ERROR: no hay memoria\n");
		return 1;
	}
	if (!cargarParticion(particion)){
		free(particion);
		return 1;
	}

	// Cada estructura apunta a su bloque dentro del array (no se copia nada)
	EXT_DATOS*             bloques    = (EXT_DATOS*) particion;
	EXT_SIMPLE_SUPERBLOCK* sb         = (EXT_SIMPLE_SUPERBLOCK*) &bloques[0];
	EXT_BYTE_MAPS*         mapas      = (EXT_BYTE_MAPS*) &bloques[1];
	EXT_BLQ_INODOS*        blqInodos  = (EXT_BLQ_INODOS*) &bloques[2];
	EXT_ENTRADA_DIR*       directorio = (EXT_ENTRADA_DIR*) &bloques[3];
	EXT_SIMPLE_INODE*      inodos     = blqInodos->blq_inodos;

	int salir = 0;

	do {
		printf(">> ");
		char* linea = leeLineaDinamica(stdin);
		if (linea == NULL){								// Fin de la entrada: como salir
			guardarParticion(particion);
			break;
		}

		char* orden = strtok(linea, " ");
		char* arg1  = strtok(NULL, " ");
		char* arg2  = strtok(NULL, " ");
		char* extra = strtok(NULL, " ");

		int nargs = 0;									// Cuantos argumentos se han escrito
		if (arg1 != NULL) nargs++;
		if (arg2 != NULL) nargs++;
		if (extra != NULL) nargs++;

		if (orden != NULL){
			pasarAMinusculas(orden);					// Copy = copy

			if (!comandoValido(orden, nargs))
				printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
			else if (strcmp(orden, "info") == 0)
				info(sb);
			else if (strcmp(orden, "bytemaps") == 0)
				bytemaps(mapas);
			else if (strcmp(orden, "dir") == 0)
				dir(directorio, inodos);
			else if (strcmp(orden, "imprimir") == 0)
				imprimir(directorio, inodos, bloques, arg1);
			else {
				// rename, remove, copy y salir cambian la particion: se guarda
				if (strcmp(orden, "rename") == 0)
					renombrar(directorio, arg1, arg2);
				else if (strcmp(orden, "remove") == 0)
					borrar(directorio, inodos, mapas, sb, arg1);
				else if (strcmp(orden, "copy") == 0)
					copiar(directorio, inodos, mapas, sb, bloques, arg1, arg2);
				else if (strcmp(orden, "salir") == 0)
					salir = 1;
				guardarParticion(particion);
			}
		}
		free(linea);

	} while (!salir);

	free(particion);
	return 0;
}

char* leeLineaDinamica(FILE *f){

	int   n      = 0;
	int   letra  = fgetc(f);
	char* cadena = NULL;

	if (letra == EOF) return NULL;

	while (letra != EOF && letra != '\n'){
		cadena = (char*) realloc(cadena, n + 1);
		cadena[n++] = (char)letra;
		letra = fgetc(f);
	}

	cadena = (char*) realloc(cadena, n + 1);
	cadena[n] = '\0';
	return cadena;
}

// Lee particion.bin byte a byte. Devuelve 1 si se ha leido entera
int cargarParticion(char* particion){

	FILE* fd = fopen(FICHERO, "rb");
	if (fd == NULL){
		printf("ERROR: no se puede abrir %s\n", FICHERO);
		return 0;
	}

	int n = 0;
	int letra = getc(fd);
	while (letra != EOF && n < TAM_PARTICION){
		particion[n++] = (char)letra;
		letra = getc(fd);
	}
	fclose(fd);

	if (n != TAM_PARTICION){
		printf("ERROR: %s incompleto (%d bytes)\n", FICHERO, n);
		return 0;
	}
	return 1;
}

// Vuelve a escribir la particion entera en particion.bin
void guardarParticion(char* particion){

	FILE* fd = fopen(FICHERO, "wb");
	if (fd == NULL){
		printf("ERROR: no se puede guardar %s\n", FICHERO);
		return;
	}
	for (int i = 0; i < TAM_PARTICION; i++)
		putc(particion[i], fd);
	fclose(fd);
}

void pasarAMinusculas(char* cadena){

	for (int i = 0; cadena[i] != '\0'; i++)
		if (cadena[i] >= 'A' && cadena[i] <= 'Z')
			cadena[i] = cadena[i] + 32;
}

// Devuelve 1 si el comando existe y lleva el numero de argumentos correcto
int comandoValido(char* orden, int nargs){

	int necesarios = -1;								// -1: el comando no existe

	if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
	    strcmp(orden, "dir") == 0  || strcmp(orden, "salir") == 0)
		necesarios = 0;
	if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0)
		necesarios = 1;
	if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0)
		necesarios = 2;

	if (necesarios == nargs) return 1;
	return 0;
}

// Devuelve la posicion del fichero en el directorio o -1 si no existe.
// Las entradas libres tienen inodo FFFFH (su nombre es basura)
int buscaFich(EXT_ENTRADA_DIR* directorio, char* nombre){

	for (int i = 1; i < MAX_FICHEROS; i++)
		if (directorio[i].dir_inodo != NULL_INODO && strcmp(directorio[i].dir_nfich, nombre) == 0)
			return i;
	return -1;
}

void info(EXT_SIMPLE_SUPERBLOCK* sb){

	printf("Bloque %d Bytes\n", sb->s_block_size);
	printf("inodos particion = %d\n", sb->s_inodes_count);
	printf("inodos libres = %d\n", sb->s_free_inodes_count);
	printf("Bloques particion = %d\n", sb->s_blocks_count);
	printf("Bloques libres = %d\n", sb->s_free_blocks_count);
	printf("Primer bloque de datos = %d\n", sb->s_first_data_block);
}

void bytemaps(EXT_BYTE_MAPS* mapas){

	printf("Inodos :");
	for (int i = 0; i < MAX_INODOS; i++)
		printf("%d ", mapas->bmap_inodos[i]);
	printf("\nBloques [0-25] :");
	for (int i = 0; i < 25; i++)
		printf("%d ", mapas->bmap_bloques[i]);
	printf("\n");
}

void dir(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos){

	for (int i = 1; i < MAX_FICHEROS; i++){
		if (directorio[i].dir_inodo == NULL_INODO) continue;

		int ninodo = directorio[i].dir_inodo;
		printf("%-16s tamaño:%-8d inodo:%d bloques:", directorio[i].dir_nfich,
		       inodos[ninodo].size_fichero, ninodo);
		for (int j = 0; j < MAX_NUMS_BLOQUE_INODO && inodos[ninodo].i_nbloque[j] != NULL_BLOQUE; j++)
			printf(" %d", inodos[ninodo].i_nbloque[j]);
		printf("\n");
	}
}

void renombrar(EXT_ENTRADA_DIR* directorio, char* antiguo, char* nuevo){

	int pos = buscaFich(directorio, antiguo);

	if (pos == -1){
		printf("ERROR: Fichero %s no encontrado\n", antiguo);
		return;
	}
	if (buscaFich(directorio, nuevo) != -1){
		printf("ERROR: El fichero %s ya existe\n", nuevo);
		return;
	}
	strncpy(directorio[pos].dir_nfich, nuevo, LEN_NFICH - 1);
	directorio[pos].dir_nfich[LEN_NFICH - 1] = '\0';
}

// Recorre los bloques en el orden del inodo e imprime size_fichero letras
void imprimir(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_DATOS* bloques, char* nombre){

	int pos = buscaFich(directorio, nombre);

	if (pos == -1){
		printf("ERROR: Fichero %s no encontrado\n", nombre);
		return;
	}
	int ninodo = directorio[pos].dir_inodo;
	char letra = '\n';

	for (int i = 0; i < inodos[ninodo].size_fichero; i++){
		letra = bloques[inodos[ninodo].i_nbloque[i / SIZE_BLOQUE]].dato[i % SIZE_BLOQUE];
		printf("%c", letra);
	}
	if (letra != '\n') printf("\n");					// El prompt siempre en una linea nueva
}

// Libera inodo, bloques y entrada del directorio. Los datos no se borran
void borrar(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_BYTE_MAPS* mapas,
            EXT_SIMPLE_SUPERBLOCK* sb, char* nombre){

	int pos = buscaFich(directorio, nombre);

	if (pos == -1){
		printf("ERROR: Fichero %s no encontrado\n", nombre);
		return;
	}
	int ninodo = directorio[pos].dir_inodo;

	for (int j = 0; j < MAX_NUMS_BLOQUE_INODO; j++){
		if (inodos[ninodo].i_nbloque[j] != NULL_BLOQUE){
			mapas->bmap_bloques[inodos[ninodo].i_nbloque[j]] = 0;
			sb->s_free_blocks_count++;
		}
		inodos[ninodo].i_nbloque[j] = NULL_BLOQUE;
	}
	inodos[ninodo].size_fichero = 0;
	mapas->bmap_inodos[ninodo] = 0;
	sb->s_free_inodes_count++;
	strcpy(directorio[pos].dir_nfich, "");
	directorio[pos].dir_inodo = NULL_INODO;
}

// Copia el fichero en el primer inodo libre y en los primeros bloques libres
void copiar(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_BYTE_MAPS* mapas,
            EXT_SIMPLE_SUPERBLOCK* sb, EXT_DATOS* bloques, char* origen, char* destino){

	int pos = buscaFich(directorio, origen);

	if (pos == -1){
		printf("ERROR: Fichero %s no encontrado\n", origen);
		return;
	}
	if (buscaFich(directorio, destino) != -1){
		printf("ERROR: El fichero %s ya existe\n", destino);
		return;
	}

	int norig = directorio[pos].dir_inodo;
	int nbloques = 0;									// Bloques que ocupa el original
	for (int j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
		if (inodos[norig].i_nbloque[j] != NULL_BLOQUE) nbloques++;

	if (sb->s_free_inodes_count == 0 || sb->s_free_blocks_count < nbloques){
		printf("ERROR: No hay espacio libre para copiar %s\n", origen);
		return;
	}

	int entrada = 1;
	while (entrada < MAX_FICHEROS && directorio[entrada].dir_inodo != NULL_INODO) entrada++;	// Primera vacante
	if (entrada == MAX_FICHEROS){
		printf("ERROR: El directorio esta lleno\n");
		return;
	}

	int ninodo = 3;
	while (mapas->bmap_inodos[ninodo] == 1) ninodo++;		// Primer inodo libre
	mapas->bmap_inodos[ninodo] = 1;
	sb->s_free_inodes_count--;
	inodos[ninodo].size_fichero = inodos[norig].size_fichero;

	for (int j = 0; j < MAX_NUMS_BLOQUE_INODO; j++){
		inodos[ninodo].i_nbloque[j] = NULL_BLOQUE;
		if (inodos[norig].i_nbloque[j] == NULL_BLOQUE) continue;

		int b = PRIM_BLOQUE_DATOS;
		while (mapas->bmap_bloques[b] == 1) b++;				// Primer bloque libre
		bloques[b] = bloques[inodos[norig].i_nbloque[j]];		// Copia los 512 bytes
		mapas->bmap_bloques[b] = 1;
		sb->s_free_blocks_count--;
		inodos[ninodo].i_nbloque[j] = b;
	}

	strncpy(directorio[entrada].dir_nfich, destino, LEN_NFICH - 1);
	directorio[entrada].dir_nfich[LEN_NFICH - 1] = '\0';
	directorio[entrada].dir_inodo = ninodo;
}
