#include "eliteset.h"
#include "memory.h"
#include "array.h"

long getCombinationHash(t_array * combination, int apArraySize){
	unsigned long sum = (long) arrayGet(arrayGet(combination,0),1);
	int base = apArraySize;
	for (int f = 0; f < arrayLength(combination); f++) {
		sum = sum * base + (long) arrayGet(arrayGet(combination,f),1);
	}
	return sum;
}

int checkSameCombination(t_array * c1, t_array * c2){
	for (int f = 0; f < arrayLength(c1); f++) {
		if((long) arrayGet(arrayGet(c1,f),1) != (long) arrayGet(arrayGet(c2,f),1)){
			return 0;
		}
		if((long) arrayGet(arrayGet(c1,f),0) != (long) arrayGet(arrayGet(c2,f),0)){
			return 0;
		}
	}
	return 1;
}

t_eliteSetValueEntry * eliteSetValueEntryNew(){
	t_eliteSetValueEntry * entry;
	MALLOC(entry, sizeof(t_eliteSetValueEntry));
	return entry;
}

t_eliteSet * eliteSetNew(int maxSize, int hashSize){
	
	t_eliteSet * elite;
	MALLOC(elite, sizeof(t_eliteSet));
	MALLOC(elite->hashStorage, sizeof(t_stateStorage));
	elite->hashStorage->hashTable = arrayNew(hashSize);
	elite->hashStorage->hashSize = 39887;
	elite->size = 0;
	elite->max_size = maxSize;
	elite->values = listNew();

	arrayClear(elite->hashStorage->hashTable);
	elite->hashStorage->usedSlots = setNew();

	return(elite);
}

void eliteSetStore(t_eliteSet * eliteSet, t_array * combination, int apArraySize, float combinationResult){
	//printf("EliteStore\n");

	unsigned long combinationHash = getCombinationHash(combination, apArraySize);

	t_list * hashEntry;
	t_array * pCombination;

	unsigned long hash = combinationHash % eliteSet->hashStorage->hashSize;

	//printf("NEW Combination Hash:%lu -> Result: %f\n",hash, combinationResult);
	hashEntry = arrayGet(eliteSet->hashStorage->hashTable, hash);
	if (hashEntry) {
		for (pCombination = listBegin(hashEntry); pCombination; pCombination = listNext(hashEntry)) {
			if(checkSameCombination(combination, pCombination)){
				printf("Same combination detected in elite set!\n");
				return;
			}
		}
	} 

	/*
	int idx = 0;
	t_eliteSetValueEntry * eliteValue = listBegin(eliteSet->values);
	while (eliteValue && eliteValue->value > combinationResult){ 
		eliteValue = listNext(eliteSet->values);
		idx++;
	}
	*/

	
	int idx = listLength(eliteSet->values);
	t_eliteSetValueEntry * eliteValue = listEnd(eliteSet->values);
	while (eliteValue && eliteValue->value < combinationResult){
		eliteValue = listPrev(eliteSet->values);
		idx--;
	}



	if(idx == listLength(eliteSet->values) && eliteSet->size == eliteSet->max_size){
		return;
	}

	t_array * combinationCopy = arrayNew(arrayLength(combination));
	arrayCopy(combinationCopy, combination);

	if(idx >= 0) { //IF TRUE, SHOULD ADD
		t_eliteSetValueEntry * newValueEntry = eliteSetValueEntryNew();
		newValueEntry->hash = hash;
		newValueEntry->value = combinationResult;
		newValueEntry->combination = combinationCopy;
		listAddAtIndex(eliteSet->values, newValueEntry, idx);
		if(!hashEntry){
			hashEntry = listNew();
			arraySet(eliteSet->hashStorage->hashTable, hash, hashEntry);
			setAdd(eliteSet->hashStorage->usedSlots, hash);
		}
		listAdd(hashEntry, combinationCopy);
		if(eliteSet->size == eliteSet->max_size){ //IF TRUE, DELETE WORST VALUE
			t_eliteSetValueEntry * worstElite = listEnd(eliteSet->values);
			t_array * worstCombination = worstElite->combination;
			unsigned long worstHash = worstElite->hash;
			t_list * hashEntryWithWorst = arrayGet(eliteSet->hashStorage->hashTable, worstElite->hash);
			arrayFree(worstCombination);
			if (hashEntryWithWorst) {
				listDel(hashEntryWithWorst, worstCombination);
				if(listLength(hashEntryWithWorst) == 0){
					arraySet(eliteSet->hashStorage->hashTable, worstHash, NULL);
					setDel(eliteSet->hashStorage->usedSlots, worstHash);
				}
			}
			listDelLast(eliteSet->values);
		} else {
			eliteSet->size = eliteSet->size + 1;
		}
	}
	//eliteSetPrintValues(eliteSet);
}

void eliteSetFree(t_eliteSet * elite){
	listFree(elite->values);
	free(elite->values);
	setFree(elite->hashStorage->usedSlots);
	free(elite->hashStorage->usedSlots);
	arrayFree(elite->hashStorage->hashTable);
	free(elite->hashStorage->hashTable);
	free(elite->hashStorage);
}

void eliteSetPrintValues(t_eliteSet * eliteSet){
	t_eliteSetValueEntry * eliteValue = listBegin(eliteSet->values);
	printf("Elite: ");
	while (eliteValue){
		printf("%ld -> %f, ",eliteValue->hash, eliteValue->value);
		eliteValue = listNext(eliteSet->values);
	}
	printf("\n");
}