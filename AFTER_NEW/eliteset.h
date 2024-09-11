#ifndef __ELITESET_H__
#define __ELITESET_H__

#include "list.h"
#include "set.h"
#include "array.h"
#include "state.h"
#include "graph.h"

typedef struct {
	unsigned long hash;
	float value;
	t_array * combination;
} t_eliteSetValueEntry;

typedef struct {
	int size;
	int max_size;
	t_list * values;
	t_stateStorage * hashStorage;
} t_eliteSet;

void eliteSetPrintValues(t_eliteSet * eliteSet);
void eliteSetStore(t_eliteSet * eliteSet, t_array * combination, int apArraySize, float combinationResult);
t_eliteSet * eliteSetNew(int maxSize, int hashSize);
t_eliteSetValueEntry * eliteSetValueEntryNew();
long getCombinationHash(t_array * combination, int apArraySize);
void eliteSetFree(t_eliteSet * elite);

#endif

