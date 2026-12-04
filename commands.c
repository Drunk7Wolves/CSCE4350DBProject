//caelan  Templeton - cdt0213 - CSCE4350O

/*
commands.c - one funct per command, 
one big command for routing all other cmds for
*/

#include "commands.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "helper.h"
//error macros (i guess I don't need this explanation but macros are kinda fun)
#define ERR_ARGS "ERR wrong number of arguments"
#define ERR_TYPE "ERR wrong type"
#define ERR_INT "ERR value is not an integer"

//only work if type is wanted, *wrong is for if incorrect easy binary to indicate
static Entry *find_typed(const char *key,ValueType type,int *wrong){
	Entry *entry =find_entry(key);
	*wrong =0;
	if (entry != NULL && entry->type != type){
		reply(ERR_TYPE);
		*wrong = 1;
		return NULL;
		}
	return entry;
}

// START of SQL Commands :3
// SET <key> <value...
static void cmd_set(char *w[], int n) {
	if (n < 3){
		reply(ERR_ARGS);
		return;
	}
	char *value = join_words(&w[2], n-2);
	set_string(w[1], value);
	free(value);
	log_command(w, n);
	reply("OK");
}

// GET <key>
static void cmd_get(char *w[], int n){
	if (n != 2){
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_STRING, &wrong);
	if (wrong){
		return;
	}
	reply(entry ? entry->str : NIL_REPLY);
}

// DEL <key> [key ...] 
static void cmd_del(char *w[], int n){
	if (n < 2){
		reply(ERR_ARGS);
		return;
	}
	int removed=0;
	for (int i=1; i < n; i++){
		if (find_entry(w[i]) != NULL) {// skips already-expired keys
			removed += delete_entry(w[i]);
		}
	}
	log_command(w, n);
	reply_int(removed);
}

// EXISTS <key> [key ...]
static void cmd_exists(char *w[], int n){
	if (n < 2) {
		reply(ERR_ARGS);
		return;
	}
	int found=0;
	for (int i = 1; i < n; i++) {
		if (find_entry(w[i]) != NULL) {
			found++;
		}
	}
	reply_int(found);
}


//MSET
static void cmd_mset(char *w[], int n) {
	if (n < 3 || (n - 1) % 2 != 0) {
		reply(ERR_ARGS);
		return;
	}
	for (int i=1; i < n; i+=2) {
		set_string(w[i], w[i+1]);
	}
	log_command(w, n);
	reply("OK");
}

//MGET
static void cmd_mget(char *w[], int n) {
	if (n<2) {
		reply(ERR_ARGS);
		return;
	}
	for (int i=1; i < n; i++) {
		Entry *entry = find_entry(w[i]);
		if (entry != NULL && entry->type == TYPE_STRING) {
			reply(entry->str);
		} else{
			reply(NIL_REPLY);
		}
	}
}

//EXPIRE
static void cmd_expire(char *w[], int n) {
	long long seconds;
	if (n != 3 || !parse_integer(w[2], &seconds)) {
		reply(n!=3 ? ERR_ARGS : ERR_INT);
		return;
	}
	Entry *entry = find_entry(w[1]);
	if (entry == NULL) {
		reply_int(0);
		return;
	}
	entry->expires_at = time(NULL) + (time_t)seconds;

//logtime
	char stamp[32];
	snprintf(stamp, sizeof(stamp), "%lld", (long long)entry->expires_at);
	char *line[3] = {"EXPIREAT", w[1], stamp};
	log_command(line, 3);
	reply_int(1);
}

//EXPIREAT
static void cmd_expireat(char *w[], int n) {
	long long when;
	if (n != 3 || !parse_integer(w[2], &when)) {
		reply(n != 3 ? ERR_ARGS : ERR_INT);
		return;
	}
	Entry *entry = find_entry(w[1]);
	if (entry == NULL) {
		reply_int(0);
		return;
	}
	entry->expires_at=(time_t)when;
	log_command(w, n);
	reply_int(1);
}

//TTL (time to live, i always forgor this acroynym)
static void cmd_ttl(char *w[], int n) {
	if (n != 2) {
		reply(ERR_ARGS);
		return;
	}
	Entry *entry = find_entry(w[1]);
	if (entry == NULL) {
		reply_int(-2);
	} else if (entry->expires_at == 0) {
		reply_int(-1);
	} else {
		reply_int((long long)(entry->expires_at - time(NULL)));
	}
}


//compare strings,
static int compare_strings(const void *a, const void *b){
	return strcmp(*(char *const *)a, *(char *const *)b);
}

//RANGE
static void cmd_range(char *w[], int n) {
	if (n!=3) {
		reply(ERR_ARGS);
		return;
	}

//counts key
	int total = 0;
	for (Entry *e = first_entry(); e != NULL; e = e->next) {
		total++;
	}
	char **keys = malloc(sizeof(char *) * (total + 1));
	if (keys == NULL) {
		reply("ERR out of memory");
		return;
	}
	int found = 0;
	for (Entry *e = first_entry(); e != NULL; e = e->next) {
		if (strcmp(e->key, w[1]) >= 0 && strcmp(e->key, w[2]) <= 0) {
			keys[found++] = copy_string(e->key);
		}
	}

//sort alpha
	qsort(keys, found, sizeof(char *), compare_strings);

//prints (skip expie)
	for (int i = 0; i < found; i++) {
		if (find_entry(keys[i]) != NULL) {
			reply(keys[i]);
		}
		free(keys[i]);
	}
	free(keys);
	reply("END");
}

//BGEIN
static void cmd_begin(int n) {
	if (n != 1) {
		reply(ERR_ARGS);
	} else if (g_in_transaction) {
		reply("ERR transaction already started");
	} else {
		begin_transaction();
		reply("OK");
	}
}

//COMMIT
static void cmd_commit(int n) {
	if (n != 1) {
		reply(ERR_ARGS);
	} else if (!g_in_transaction) {
		reply("ERR no transaction");
	} else {
		commit_transaction();
		reply("OK");
	}
}
//ABORT
static void cmd_abort(int n) {
	if (n != 1) {
		reply(ERR_ARGS);
	} else if (!g_in_transaction) {
		reply("ERR no transaction");
	} else {
		abort_transaction();
		reply("OK");
	}
}

//HSET (Hash SEt)
static void cmd_hset(char *w[], int n) {
	if (n < 4) {
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_HASH, &wrong);
	if (wrong) {
		return;
	}
	if (entry == NULL) {
		entry = create_entry(w[1], TYPE_HASH);
	}
	char *value = join_words(&w[3], n - 3);
	int added = hash_set(entry, w[2], value);
	free(value);
	log_command(w, n);
	reply_int(added);
}

//HGET (hash get)
static void cmd_hget(char *w[], int n){
	if (n != 3) {
		reply(ERR_ARGS);
		 return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_HASH, &wrong);
	if (wrong) {
		return;
	}
	const char *value = entry ? hash_get(entry, w[2]) : NULL;
	reply(value ? value : NIL_REPLY);
}

//HGETALL (hash get All)
static void cmd_hgetall(char *w[], int n) {
	if (n != 2) {
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_HASH, &wrong);
	if (wrong || entry == NULL) {
		return; //if missing no work
	}
	for (Field *f = entry->fields; f != NULL; f = f->next) {
		reply(f->name);
		reply(f->value);
	}
}

// LPUSH
static void cmd_push(char *w[], int n, int at_front) {
	if (n < 3) {
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_LIST, &wrong);
	if (wrong) {
		return;
	}
	if (entry == NULL) {
		entry = create_entry(w[1], TYPE_LIST);
	}
	for (int i = 2; i < n; i++) {
		if (at_front) {
			list_push_front(entry, w[i]);
		} else{
			list_push_back(entry, w[i]);
		}
	}
	log_command(w, n);
	reply_int(entry->count);
}

//popcmd
static void cmd_pop(char *w[], int n, int from_front) {
	if (n != 2) {
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_LIST, &wrong);
	if (wrong) {
		return;
	}
	if (entry == NULL || entry->count == 0) {
		reply(NIL_REPLY);
		return;
	}

	char *item;
	if (from_front){
		item = entry->items[0];
		memmove(&entry->items[0], &entry->items[1], sizeof(char *) * (entry->count - 1));
	} else{
		item = entry->items[entry->count - 1];
	}
	entry->count--;

	reply(item);
	free(item);
	if (entry->count == 0) {
		delete_entry(w[1]); //empty goes away
	}
	log_command(w, n);
}

//LLEN (o if none)
static void cmd_llen(char *w[], int n) {
	if (n != 2) {
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_LIST, &wrong);
	if (wrong) {
		return;
	}
	reply_int(entry ? entry->count : 0);
}


//LRANGE
static void cmd_lrange(char *w[], int n) {
	long long start, stop;
	if (n!=4) {
		reply(ERR_ARGS);
		return;
	}
	if (!parse_integer(w[2], &start) || !parse_integer(w[3], &stop)) {
		reply(ERR_INT);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_LIST, &wrong);
	if (wrong || entry == NULL) {
		return; //missinglist prints nothing
	}

	if (start < 0) {
		start += entry->count;
	}
	if (stop < 0) {
		stop += entry->count;
	}
	if (start < 0) {
		start = 0;
	}
	if (stop >= entry->count) {
		stop = entry->count - 1;
	}
	for (long long i = start; i <= stop; i++) {
		reply(entry->items[i]);
	}	
}

//INCR (counter 
static void cmd_add(char *w[], int n, long long amount) {
	if (n != 2) {
		reply(ERR_ARGS);
		return;
	}
	int wrong;
	Entry *entry = find_typed(w[1], TYPE_STRING, &wrong);
	if (wrong) {
		return;
	}

	long long value = 0;
	if (entry != NULL && !parse_integer(entry->str, &value)) {
		reply(ERR_INT);
		return;
	}
	value += amount;

	char text[32];
	snprintf(text, sizeof(text), "%lld", value);
	if (entry == NULL) {
		set_string(w[1], text);
	} else {
		free(entry->str);
		entry->str = copy_string(text);
	}
	log_command(w, n);
	reply_int(value);
}

//FLUSHDB
static void cmd_flushdb(char *w[], int n) {
	if (n != 1) {
		reply(ERR_ARGS);
		return;
	}
	clear_all_entries();
	log_command(w,n);
	reply("OK");
}

//reads input, ie first word, then goes to associated funct
int run_command(char *line) {//
	char *w[MAX_ARGS];
	int n = split_words(line, w, MAX_ARGS);
	if (n == 0) {
		return 0; //if blank, go here, aka ignore
	}

//need to UPPER
	for (char *p = w[0]; *p != '\0'; p++) {
		*p = (char)toupper((unsigned char)*p);
	}
	const char *cmd = w[0];

	if (strcmp(cmd, "EXIT") == 0 || strcmp(cmd, "QUIT") == 0) {
		return 1;
	} else if (strcmp(cmd, "SET") == 0) {
		cmd_set(w, n);
	} else if (strcmp(cmd, "GET") == 0) {
		cmd_get(w, n);
	} else if (strcmp(cmd, "DEL") == 0) {
		cmd_del(w, n);
	} else if (strcmp(cmd, "EXISTS") == 0) {
		cmd_exists(w, n);
	} else if (strcmp(cmd, "MSET") == 0) {
		cmd_mset(w, n);
	} else if (strcmp(cmd, "MGET") == 0) {
		cmd_mget(w, n);
	} else if (strcmp(cmd, "EXPIRE") == 0) {
		cmd_expire(w, n);
	} else if (strcmp(cmd, "EXPIREAT") == 0) {
		cmd_expireat(w, n);
	} else if (strcmp(cmd, "TTL") == 0) {
		cmd_ttl(w, n);
	} else if (strcmp(cmd, "RANGE") == 0) {
		cmd_range(w, n);
	} else if (strcmp(cmd, "BEGIN") == 0) {
		cmd_begin(n);
	} else if (strcmp(cmd, "COMMIT") == 0) {
		cmd_commit(n);
	} else if (strcmp(cmd, "ABORT") == 0) {
		cmd_abort(n);
	} else if (strcmp(cmd, "HSET") == 0) {
		cmd_hset(w, n);
	} else if (strcmp(cmd, "HGET") == 0) {
		cmd_hget(w, n);
	} else if (strcmp(cmd, "HGETALL") == 0) {
		cmd_hgetall(w, n);
	} else if (strcmp(cmd, "LPUSH") == 0) {
		cmd_push(w, n, 1);
	} else if (strcmp(cmd, "RPUSH") == 0) {
		cmd_push(w, n, 0);
	//added next several in as new cmds, should help errors from gradebot
	} else if (strcmp(cmd, "LPOP") == 0) {
		cmd_pop(w, n, 1);
	} else if (strcmp(cmd, "RPOP") == 0) {
		cmd_pop(w, n, 0);
	} else if (strcmp(cmd, "LLEN") == 0) {
		cmd_llen(w, n);
	} else if (strcmp(cmd, "LRANGE") == 0) {
		cmd_lrange(w, n);
	} else if (strcmp(cmd, "INCR") == 0) {
		cmd_add(w, n, 1);
	} else if (strcmp(cmd, "DECR") == 0) {
		cmd_add(w, n, -1);
	} else if (strcmp(cmd, "FLUSHDB") == 0) {
		cmd_flushdb(w, n);
	} else {
		reply("ERR unknown command"); //seeing too much, checkprev elseifs
	}
	return 0;
}
