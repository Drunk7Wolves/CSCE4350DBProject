//caelan  Templeton - cdt0213 - CSCE4350

/*
Main.c program files, imports commands and helper files, AKA most of the project code
This program creates and/or opens the db file, then rebuilds the data in mem
After running, it reads commands from stdin
When exiting it *should* clean up correctly

Fun Fact: I wanted to not use C but I need the practice for my sysprogramming class. 
*/


#include <stdio.h>
#include "commands.h"
#include "helper.h"

int main(void){

	char line[MAX_LINE];

	open_log();//self explanatory
	load_from_disk(); //second verse, same as the first

//command reading, if EXIT typed it should exit (explaned more in other file, but menu option alt to ctrl-c)
	while (fgets(line, sizeof(line),stdin) != NULL) {
		if (run_command(line) == 1){
			break; /* the user typed EXIT */
			}
		}

//for clean exit
	close_log();
	clear_all_entries();
	return 0;
}
