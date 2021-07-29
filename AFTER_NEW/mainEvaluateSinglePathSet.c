#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <time.h>
#include <sys/resource.h>

#define _ISOC99_SOURCE
#include <math.h>

#include "graph.h"
#include "parserOnlyPaths.h"
#include "prefixTree.h"
#include "list.h"
#include "array.h"
#include "simulationh2.h"
#include "memory.h"
#include "float.h"

#include "heuristics.h"
#include "dijkstra.h"

//#include "evaluateSimulationAux.h"
//#include "evaluateSimulationAuxB.h"

void freeReturn(t_return * r){
	free(r->delayFlows);
	free(r->meanIntervalPerFlow);
	free(r->packetsLossPerFlow);
	free(r->optimal->timeBetweenStates);
	free(r->optimal->packetDeliveredBetweenStates);
	free(r->optimal->packetSentBetweenStates);
	free(r->optimal);
}

void freeArrayWithArray(t_array * p){
	for (int i = 0; i < arrayLength(p); i++) {
		t_array * a = arrayGet(p, i);
		arrayFree(a);
		free(a);
	}
	arrayFree(p);
}

t_list * buildCombinations(t_array * staArray, int sta_index, t_array * apArray, t_array * linksArray){
	t_list * combinations = listNew();
	for (int i = 0; i < arrayLength(apArray); i++) {
		t_array * link = arrayNew(3);
		arraySet(link, 0, arrayGet(staArray, sta_index));
		arraySet(link, 1, arrayGet(arrayGet(apArray, i),0));
		arraySet(link, 2, arrayGet(arrayGet(apArray, i),1));
		//printf("Link combination: %d -> %d - CH%d\n", (int) arrayGet(staArray, sta_index), (int) arrayGet(arrayGet(apArray, i),0), arrayGet(arrayGet(apArray, i),1));
		arraySet(linksArray, sta_index, link);
		if(sta_index + 1 < arrayLength(staArray)){
			t_list * comb_aux = buildCombinations(staArray, sta_index + 1, apArray, linksArray);
			t_array * comb;
			for (comb = listBegin(comb_aux); comb; comb = listNext(comb_aux)) { // TRANSFER from comb_aux to combinations;
				/*
				printf("********\nTransfer:\n");
				for (int j = 0; j < arrayLength(comb); j++) {
					printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(comb, j), 0), (int) arrayGet(arrayGet(comb, j), 1));
				}
				*/
				listAdd(combinations, comb);
			}
			listFree(comb_aux);
			free(comb_aux);
		} else {
			/*
			printf("********\nAssociations:\n");
			for (int j = 0; j < arrayLength(linksArray); j++) {
				printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(linksArray, j), 0), (int) arrayGet(arrayGet(linksArray, j), 1));
			}
			printf("********\n");
			*/
			t_array * combination = arrayNew(arrayLength(linksArray));
			arrayCopy(combination, linksArray);
			listAdd(combinations, combination);
		}
	}
	return combinations;
}

void disableLinksInDifferentChannels(t_graph * graph, t_array * combination){
	for (int i=0; i < arrayLength(combination) - 1;i++){
		for (int j=i+1; j < arrayLength(combination); j++){
			if ((int) arrayGet(arrayGet(combination, i), 2) != (int) arrayGet(arrayGet(combination, j), 2)){ //Check channels
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 1), (int) arrayGet(arrayGet(combination, j), 1));
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, i), 1), (int) arrayGet(arrayGet(combination, j), 1)); //AP CH X -> AP CH Y
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 1), (int) arrayGet(arrayGet(combination, j), 0));
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, i), 1), (int) arrayGet(arrayGet(combination, j), 0)); //AP CH X -> STA CH Y
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 0), (int) arrayGet(arrayGet(combination, j), 1));
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, i), 0), (int) arrayGet(arrayGet(combination, j), 1)); //STA CH X -> AP CH Y
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 0), (int) arrayGet(arrayGet(combination, j), 0));
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, i), 0), (int) arrayGet(arrayGet(combination, j), 0)); //STA CH X -> STA CH Y

				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, j), 1), (int) arrayGet(arrayGet(combination, i), 1)); //AP CH Y -> AP CH X
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, j), 1), (int) arrayGet(arrayGet(combination, i), 0)); //AP CH Y -> STA CH X
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, j), 0), (int) arrayGet(arrayGet(combination, i), 1)); //STA CH Y -> AP CH X
				graphDisableLink(graph, (int) arrayGet(arrayGet(combination, j), 0), (int) arrayGet(arrayGet(combination, i), 0)); //STA CH Y -> STA CH X
			}
		}
	}
}

t_array * buildPaths(t_array * combination){
	t_array * paths = arrayNew(arrayLength(combination));
	for (int j = 0; j < arrayLength(combination); j++) {
		t_array * aux = arrayNew(2);
		arraySet(aux, 0, (int) arrayGet(arrayGet(combination, j), 0));
		arraySet(aux, 1, (int) arrayGet(arrayGet(combination, j), 1));
		arraySet(paths, j, aux);
	}
	return paths;
}

void printAllCombinations(t_list * combinations){
	t_array * combination;
	for (combination = listBegin(combinations); combination; combination = listNext(combinations)) { 
		printCombination(combination);
	}
}

void printCombination(t_array * combination){
	printf("********\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		printf("Link: %d -> %d - CH%d\n", (int) arrayGet(arrayGet(combination, j), 0), (int) arrayGet(arrayGet(combination, j), 1), (int) arrayGet(arrayGet(combination, j), 2));
	}
	printf("********\n");
}

int main(int argc, char ** argv) {

	int * currentNode;
	int i, j;
	t_graph * graph;
	t_list * parsedPathList;
	t_array * currentPaths;
	t_return * r;
	t_list * parsedPath;
	t_array * newPath;
	struct rusage usage;
	t_list * flt;
	t_array * flowTimes;
	int * currentFlt;

	t_list * ftx;
	t_array * txDurations;
	int * currentTxTime;

	t_list * stas, * aps;
	int * currentSta;
	t_array * apArray;
	t_array * staArray;
	t_array * linksArray;
	t_list * allCombinations;

	if (argc != 2) {

		fprintf(stderr, "Use: %s <input>\n", argv[0]);
		exit(1);
	}

	graph = parserParse(argv[1], & stas, & aps, & parsedPathList, & flt, & ftx);

	staArray = arrayNew(listLength(stas));
	apArray = arrayNew(listLength(aps));
	linksArray = arrayNew(listLength(stas));

	int index = 0;
	for (currentSta = listBegin(stas); currentSta; currentSta = listNext(stas)) {
		//printf(">>>> %d", (void *) ((unsigned long) (* currentAp)));
		arraySet(staArray, index, (void *) ((unsigned long) (* currentSta)));
		index++;
	}
	index = 0;
	t_array * ap_channel_tuple;
	for (ap_channel_tuple = listBegin(aps); ap_channel_tuple; ap_channel_tuple = listNext(aps)) {

		//printf("AP: %d - CH%d\n", (int) arrayGet(ap_channel_tuple, 0), (int) arrayGet(ap_channel_tuple, 1));
		arraySet(apArray, index, ap_channel_tuple);
		index++;
	}

	allCombinations = buildCombinations(staArray, 0, apArray, linksArray);

	//printAllCombinations(allCombinations);

	printf("%d combinations were generated for %d stations and %d APs.\n", listLength(allCombinations), arrayLength(staArray), arrayLength(apArray));
	
	//exit(0);

	currentPaths = arrayNew(listLength(parsedPathList));

	flowTimes = arrayNew(listLength(flt));
	listBegin(flt);

	txDurations = arrayNew(listLength(ftx));
	listBegin(ftx);

	i = 0;

	for (parsedPath = listBegin(parsedPathList); parsedPath; parsedPath = listNext(parsedPathList)) {

		currentFlt = listCurrent(flt);
		arraySet(flowTimes, i, (void *) ((unsigned long) (* currentFlt))); // atribui o intevalo do fluxo

		currentTxTime = listCurrent(ftx);
		arraySet(txDurations, i, (void *) ((unsigned long) (* currentTxTime))); // atribui o tempo de transmissao de um frame

		j = 0;
		newPath = arrayNew(listLength(parsedPath));
		for (currentNode = listBegin(parsedPath); currentNode; currentNode = listNext(parsedPath)) {
			arraySet(newPath, j++, (void *) ((unsigned long) (* currentNode)));
		}

		listFreeWithData(parsedPath);
		arraySet(currentPaths, i++, newPath);
		listNext(flt);
		listNext(ftx);
	}
	listFreeWithData(flt);
	free(flt);
	listFreeWithData(ftx);
	free(ftx);
	listFreeWithData(parsedPathList);
	free(parsedPathList);
		
#ifdef OLD

	printf("Trying path set:\n");
	for (i = 0; i < arrayLength(currentPaths); i++) {

		for (j = 0; j < arrayLength(arrayGet(currentPaths, i)); j++) {
			
			printf("%lu ", (unsigned long) arrayGet(arrayGet(currentPaths, i), j));
		}
		printf("\n");
	}
fflush(stdout);
#endif

	/*
	printf("Original Cost:%d\n", graphGetCost(graph,0,3));
	graphDisableLink(graph,0,3);
	graphPrint(graph);
	printf("Altered Cost:%d\n", graphGetCost(graph,0,3));
	graphReenableAll(graph);
	printf("Restored Graph:\n");
	graphPrint(graph);
	printf("Restored Cost:%d\n", graphGetCost(graph,0,3));
	exit(0);
	*/

	t_array * bestCombination;
	float bestInterval = FLT_MAX;
	t_array * combination;
	float * bestFlows;
	MALLOC(bestFlows, sizeof(float) * arrayLength(flowTimes));
	for (combination = listBegin(allCombinations); combination; combination = listNext(allCombinations)) { 
		printf("Trying combination...\n");

		printCombination(combination);

		disableLinksInDifferentChannels(graph, combination);

		t_array * paths = buildPaths(combination);

		//graphPrint(graph);

		r = simulationSimulate(graph, paths, flowTimes, txDurations);
		//exit(0);
		float aggregatedInterval = 0;
		for (j = 0; j < i; j++) {
			printf("Flow %d cost: %.2f\n", j, r->meanIntervalPerFlow[j]);
			aggregatedInterval += r->meanIntervalPerFlow[j];
		}
		if(aggregatedInterval < bestInterval){
			bestInterval = aggregatedInterval;
			bestCombination = combination;
			for (j = 0; j < i; j++) {
				bestFlows[j] = r->meanIntervalPerFlow[j];
			}
		}
		freeReturn(r);
		free(r);
		freeArrayWithArray(paths);
		free(paths);
		graphReenableAll(graph);
		//printf("Restored Graph:");
		//graphPrint(graph);
	}

	printf("Best combination:\n");
	printCombination(bestCombination);
	printf("Best intervals:\n");
	for (j = 0; j < i; j++) {
		printf("Flow %d cost: %.2f\n", j, bestFlows[j]);
	}
	printf("Best aggregated interval: %f\n", bestInterval);
	
	/*
	r = simulationSimulate(graph, currentPaths, flowTimes, txDurations);


	for (j = 0; j < i; j++) {
		printf("Flow %d cost: %.2f\n", j, r->meanIntervalPerFlow[j]);
	}
	//printf("%.2f\n", currentCost / GRAPH_MULTIPLIER);
	return(0);
	*/

	getrusage(RUSAGE_SELF, & usage);
	printf("Done in %.6f\n", usage.ru_utime.tv_sec + usage.ru_utime.tv_usec / 1.0e6);

	freeArrayWithArray(apArray);
	//arrayFree(apArray);
	free(apArray);

	listFreeWithData(stas);
	free(stas);
	listFree(aps);
	free(aps);
	free(bestFlows);

	for (combination = listBegin(allCombinations); combination; combination = listNext(allCombinations)) {
		arrayFree(combination);
	}
	//free(combination);
	listFreeWithData(allCombinations);
	free(allCombinations);
	
	arrayFree(staArray);
	free(staArray);

	freeArrayWithArray(linksArray);
	//arrayFree(linksArray);
	free(linksArray);
	arrayFree(flowTimes);
	free(flowTimes);
	arrayFree(txDurations);
	free(txDurations);
	freeArrayWithArray(currentPaths);
	free(currentPaths);
	graphFree(graph);
	free(graph);
	return(0);
}

