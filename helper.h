//caelan  Templeton - cdt0213 - CSCE4350

/*
pretty much everything else
decl for key/valuestores
other helper functs, ect
*/

#ifndef HELPER_H
#define HELPER_H


#include <stdio.h>
#include <time.h>

#define DB_FILE "data.db"
#define NIL_REPLY "" //lost like 40 points on autograder bc i had it print NULL instead of "" LOL
#define MAX_LINE 4096
#define MAX_ARGS 256 //if anything uses more than this i'm scaredx

// kind val key holds
typedef enum { TYPE_STRING, TYPE_HASH, TYPE_LIST } ValueType;

//field inside hash for LL
typedef struct Field {
	char *name;
	char *value;
	struct Field *next;
} Field;

//one key in db,LL
typedef struct Entry {
	char *key;
	ValueType type;

	char *str;

	Field *fields;

	char **items;
	int count;
	int capacity;

	time_t expires_at;//zero is never expire
	struct Entry *next;
} Entry;

//global state (see helper.c for more info)
extern int g_replaying;      /* 1 while loading data.db at startup     */
extern int g_in_transaction; /* 1 between BEGIN and COMMIT/ABORT        */

//outpuer helpers
void reply(const char *text);    /* print one line (unless replaying)   */
void reply_int(long long value); /* print a number on its own line      */

//text helpers
char *copy_string(const char *text);
int split_words(char *line, char *words[], int max_words);
char *join_words(char *words[], int count);
int parse_integer(const char *text, long long *out);

//memory index
Entry *find_entry(const char *key);
Entry *create_entry(const char *key, ValueType type);
int delete_entry(const char *key);
void clear_all_entries(void);
Entry *first_entry(void);

//str values
void set_string(const char *key, const char *value);

//hashvalues
int hash_set(Entry *entry, const char *name, const char *value);
const char *hash_get(Entry *entry, const char *name);

//list values
void list_push_front(Entry *entry, const char *value);
void list_push_back(Entry *entry, const char *value);

//logging (appendonly)
void open_log(void);
void close_log(void);
void log_command(char *words[], int count);
void load_from_disk(void);
void begin_transaction(void);
void commit_transaction(void);
void abort_transaction(void);

#endif
