//caelan  Templeton - cdt0213 - CSCE4350

/*
everything not in main and isn't a command
bunch of helper functions, text,output,memory,ect

Note: I probs should have split this into even more files to meet modularity instruction plus be more readable.
I'm tired, sorry!
*/

#include "helper.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "commands.h"

//memory
int g_replaying = 0;//goes to 1 when rebuilding mem
int g_in_transaction = 0; // 1 when in in progress, ie between begin and abort/commit

static Entry *g_head = NULL;//linkedlists *still* make me want to explode
static FILE *g_log = NULL; //open for appending

//waits till commit cmd goes through
static char **g_pending = NULL;
static int g_pending_count = 0;
static int g_pending_capacity = 0;

//sends one line to output, 
void reply(const char *text){
	if (g_replaying) {
		return;
	}
	printf("%s\n", text);
	fflush(stdout);
}

//same as above, but for num
void reply_int(long long value) {
	char buffer[32];
	snprintf(buffer, sizeof(buffer), "%lld", value);
	reply(buffer);
}

//texthelpers

//copy of str, if in C++ i wouldn't need this but i've done C all semester so here we are
char *copy_string(const char *text) {
	size_t length = strlen(text);
	char *copy = malloc(length + 1);
	if (copy == NULL) {
		fprintf(stderr, "out of memory\n");
		exit(1);
	}
	memcpy(copy, text, length + 1);
	return copy;
}

//splitswords (string decat)
int split_words(char *line, char *words[], int max_words) {
	int count = 0;
	char *p = line;

	while (*p != '\0' && count < max_words) {
		while (isspace((unsigned char)*p)) {			
			p++;
		}
		if (*p == '\0') {
			break;
		}
		words[count++] = p;
		while (*p != '\0' && !isspace((unsigned char)*p)) {
			p++;
		}
		if (*p != '\0') {
			*p = '\0';
			p++;
		}
	}
	return count;
}

//string concat (ie words back together)
char *join_words(char *words[], int count) {
	size_t total = 1;
	for (int i = 0; i < count; i++) {
		total += strlen(words[i]) + 1;
	}

	char *result = malloc(total);
	if (result == NULL) {
		fprintf(stderr, "out of memory\n");
		exit(1);
	}
	result[0] = '\0';
	for (int i = 0; i < count; i++) {
		if (i > 0) {
			strcat(result, " ");
		}
		strcat(result, words[i]);
	}
	return result;
}

//for cases where num is put as text, yeah
int parse_integer(const char *text, long long *out) {
	char *end = NULL;
	errno = 0;
	long long value = strtoll(text, &end, 10);
	if (errno != 0 || end == text || *end != '\0') {
		return 0;
	}
	*out = value;
	return 1;
}

//LL stuff (linked list)

//free internal, then entry itself
static void free_entry(Entry *entry) {
	free(entry->key);
	free(entry->str);

	Field *field = entry->fields;
	while (field != NULL) {
		Field *next = field->next;
		free(field->name);
		free(field->value);
		free(field);
		field = next;
	}

	for (int i = 0; i < entry->count; i++) {
		free(entry->items[i]);
	}
	free(entry->items);
	free(entry);
}

//remove key, 1 if exist, 0 if no
int delete_entry(const char *key) {
	Entry *previous = NULL;
	Entry *current = g_head;

	while (current != NULL) {
		if (strcmp(current->key, key) == 0) {
			if (previous == NULL) {
				g_head = current->next;
			} else {
				previous->next = current->next;
			}
			free_entry(current);
			return 1;
		}
		previous = current;
		current = current->next;
	}
	return 0;
}

//keylookup, null if missing/expired. 
Entry *find_entry(const char *key) {
	for (Entry *e = g_head; e != NULL; e = e->next) {
		if (strcmp(e->key, key) != 0) {
			continue;
		}
//checks if key if past expiration, if so delete. (technically I could figure out a way to do this automatically
// , but I think it's fine though for this project)
		if (!g_replaying && e->expires_at != 0 && time(NULL) >= e->expires_at) {
			char *words[2];
			words[0] = "DEL";
			words[1] = copy_string(key);
			delete_entry(words[1]);
			log_command(words, 2);
			free(words[1]);
			return NULL;
		}
		return e;
	}
	return NULL;
}

//new entry to front of list
Entry *create_entry(const char *key, ValueType type) {
	Entry *entry = calloc(1, sizeof(Entry));
	if (entry == NULL) {
		fprintf(stderr, "out of memory\n");
		exit(1);
	}
	entry->key = copy_string(key);
	entry->type = type;
	entry->next = g_head;
	g_head = entry;
	return entry;
}

//remove all keys
void clear_all_entries(void) {
	while (g_head != NULL) {
		Entry *next = g_head->next;
		free_entry(g_head);
		g_head = next;
	}
}

//walk from start
Entry *first_entry(void) {
	return g_head;
}

//SET, throw old val store fresh, last write wins
void set_string(const char *key, const char *value) {
	delete_entry(key);
	Entry *entry = create_entry(key, TYPE_STRING);
	entry->str = copy_string(value);
}

//hash help functs

//set a field in hash, 1 if new, 0 if up
int hash_set(Entry *entry, const char *name, const char *value) {
	Field *last = NULL;
	for (Field *f = entry->fields; f != NULL; f = f->next) {
		if (strcmp(f->name, name) == 0) {
			free(f->value);
			f->value = copy_string(value);
			return 0;
		}
		last = f;
	}

//not found
	Field *field = calloc(1, sizeof(Field));
	if (field == NULL) {
		fprintf(stderr, "out of memory\n");
		exit(1);
	}
	field->name = copy_string(name);
	field->value = copy_string(value);
	if (last == NULL) {
		entry->fields = field;
	} else {
		last->next = field;
	}
	return 1;
}

//get value from hash, (null if not exist/nosuchfield)
const char *hash_get(Entry *entry, const char *name) {
	for (Field *f = entry->fields; f != NULL; f = f->next) {
		if (strcmp(f->name, name) == 0) {
			return f->value;
		}
	}
	return NULL;
}

//list helper functions

//room check
static void list_grow(Entry *entry) {
	if (entry->count < entry->capacity) {
		return;
	}
	int new_capacity = (entry->capacity == 0) ? 4 : entry->capacity * 2;
	char **bigger = realloc(entry->items, sizeof(char *) * new_capacity);
	if (bigger == NULL) {
		fprintf(stderr, "out of memory\n");
		exit(1);
	}
	entry->items = bigger;
	entry->capacity = new_capacity;
}

//push to start of list
void list_push_front(Entry *entry, const char *value) {
	list_grow(entry);
	/* Slide every item one slot to the right to make room at index 0. */
	memmove(&entry->items[1], &entry->items[0], sizeof(char *) * entry->count);
	entry->items[0] = copy_string(value);
	entry->count++;
}

//push to end of list
void list_push_back(Entry *entry, const char *value) {
	list_grow(entry);
	entry->items[entry->count] = copy_string(value);
	entry->count++;
}

//data writing/reading/storing

//open log
void open_log(void) {
	g_log = fopen(DB_FILE, "a");
	if (g_log == NULL) {
		fprintf(stderr, "could not open %s\n", DB_FILE);
		exit(1);
	}
}

//close logs
void close_log(void) {
	if (g_log != NULL) {
		fclose(g_log);
		g_log = NULL;
	}
}

//write
static void append_line(const char *line) {
	fprintf(g_log, "%s\n", line);
	fflush(g_log);
}

//free buffer
static void clear_pending(void) {
	for (int i = 0; i < g_pending_count; i++) {
		free(g_pending[i]);
	}
	free(g_pending);
	g_pending = NULL;
	g_pending_count = 0;
	g_pending_capacity = 0;
}

//log commnds
void log_command(char *words[], int count) {
	if (g_replaying) {
		return;
	}
	char *line = join_words(words, count);

	if (g_in_transaction) {
		if (g_pending_count == g_pending_capacity) {
			int new_capacity = (g_pending_capacity == 0) ? 8 : g_pending_capacity * 2;
			char **bigger = realloc(g_pending, sizeof(char *) * new_capacity);
			if (bigger == NULL) {
				fprintf(stderr, "out of memory\n");
				exit(1);
			}
			g_pending = bigger;
			g_pending_capacity = new_capacity;
		}
		g_pending[g_pending_count++] = line;
		return;
	}

	append_line(line);
	free(line);
}

//load from desktop
void load_from_disk(void) {
	FILE *file = fopen(DB_FILE, "r");
	if (file == NULL) {
		return; /* no file yet = empty database */
	}

	char line[MAX_LINE];
	g_replaying = 1;
	while (fgets(line,sizeof(line), file) != NULL) {
		run_command(line);
	}
	g_replaying = 0;
	fclose(file);
}

//transaction/logging helpsers
//begin
void begin_transaction(void) {
	g_in_transaction =1;
	clear_pending();
}

//commit
void commit_transaction(void) {
	for (int i = 0; i < g_pending_count; i++) {
		append_line(g_pending[i]);
	}
	clear_pending();
	g_in_transaction = 0;
}

//abort
void abort_transaction(void) {
	clear_pending();
	g_in_transaction = 0;
	clear_all_entries();
	load_from_disk();
}
