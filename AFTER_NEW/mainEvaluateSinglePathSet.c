#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <time.h>
#include <sys/resource.h>

#define _ISOC99_SOURCE
#include <math.h>

#include "graph.h"
#include "sgraph.h"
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
	int backwards = 0;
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
			if(backwards){
				for (comb = listEnd(comb_aux); comb; comb = listPrev(comb_aux)) {
					listAdd(combinations, comb);
				}
				backwards = 0;
			} else {
				for (comb = listBegin(comb_aux); comb; comb = listNext(comb_aux)) { // TRANSFER from comb_aux to combinations;
					/*
					printf("********\nTransfer:\n");
					for (int j = 0; j < arrayLength(comb); j++) {
						printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(comb, j), 0), (int) arrayGet(arrayGet(comb, j), 1));
					}
					*/
					listAdd(combinations, comb);
				}
				backwards = 1;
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

void printAllCombinations(t_graph * graph, t_list * combinations){
	t_array * combination;
	for (combination = listBegin(combinations); combination; combination = listNext(combinations)) { 
		printCombination(graph, combination);
	}
}

void printCombination(t_graph * graph, t_array * combination){
	printf("********\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		int src = (int) arrayGet(arrayGet(combination, j), 0);
		int dst = (int) arrayGet(arrayGet(combination, j), 1);
		printf("Link: %d -> %d - CH%d - TX Prob: %lf\n", src, dst, (int) arrayGet(arrayGet(combination, j), 2), (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph,src,dst));
	}
	printf("********\n");
}

void calculateLinkParameters(t_graph * graph, int src, int dst, int packetSize, int txDuration, t_link_params *** linksParams){
	double p = (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, src, dst);
	double nr = ((p * (1 + (1-p) * (2 + (1-p) * 3))) + 4 * (1-p) * (1-p) * (1-p));
	double tmp = (1-sqrt(p));
	double z = (packetSize * (1 - (tmp)*(tmp)*(tmp)*(tmp)))/round(nr);
	double airtime = (txDuration/1000000.0) * (nr/round(nr));
	//printf("Z: %lf, AT: %lf\n", z, airtime);
	//int * parameters;
	//MALLOC(parameters, sizeof(int) * 2);
	//parameters[0] = (int) round(z * GRAPH_MULTIPLIER);
	//parameters[1] = (int) round(airtime * GRAPH_MULTIPLIER);
	//return parameters; //RETURN Z and AIRTIME 

	linksParams[src][dst]->zvalue = (float) z;
	linksParams[src][dst]->airtime = (float) airtime;
	linksParams[dst][src]->zvalue = (float) z;
	linksParams[dst][src]->airtime = (float) airtime;
	//printf("%d -> %d - Z: %f, AT: %f\n", src, dst, linksParams[src][dst]->zvalue, linksParams[src][dst]->airtime);
}

double getAttemptsTotalAirTime(t_graph * graph, t_array * link, int txDuration){
	int src = arrayGet(link, 0);
	int dst = arrayGet(link, 1);
	double p = (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, src, dst);
	double nr = ((p * (1 + (1-p) * (2 + (1-p) * 3))) + 4 * (1-p) * (1-p) * (1-p));
	double airtime = (txDuration/1000000.0) * (nr/round(nr));
	//printf("P: %lf, NR: %lf, Air: %lf, TOTAL: %lf\n", p, nr, airtime, airtime*round(nr));
	//return airtime * round(nr);
	return airtime;
}

int * calculateUpperThresholds(t_graph * graph, t_array * paths, int numberOfNodes, t_array * txDurations, t_array * packetSizes){

	int * linkIndexBase;
	int numberOfFlows;
	numberOfFlows = arrayLength(paths);
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	t_graph * conflict;
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
	//graphPrint(conflict);
	t_list * neighbors;
	int * upperThresholds;
	MALLOC(upperThresholds, sizeof(int) * numberOfFlows);
	int * link;
	for (int i = 0; i < numberOfFlows; i++) {

		int packetSize = arrayGet(packetSizes, i);

		neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
		
		double airtimesSum = 0;
		for (link = listBegin(neighbors); link; link = listNext(neighbors)) {
			airtimesSum += getAttemptsTotalAirTime(graph, arrayGet(paths, *link), arrayGet(txDurations, *link));
		}

		double p = (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, (int) arrayGet(arrayGet(paths, i),0), (int) arrayGet(arrayGet(paths, i),1));
		double nr = ((p * (1 + (1-p) * (2 + (1-p) * 3))) + 4 * (1-p) * (1-p) * (1-p));

		//double uppT = ((packetSize / airtimesSum) * (1 - ((1-p)*(1-p)*(1-p)*(1-p))));
		double uppT = (1/round(nr)) * ((packetSize / airtimesSum) * (1 - ((1-sqrt(p))*(1-sqrt(p))*(1-sqrt(p))*(1-sqrt(p)))));
		//double uppT = (packetSize / airtimesSum);
		//printf("ATS: %lf, S: %d, 1 - (1- sqrt(Prob))^4: %lf, THRESH: %d\n", airtimesSum, packetSize, (1 - ((1-p)*(1-p)*(1-p)*(1-p))), (int) round(uppT));
		upperThresholds[i] = (int) round(uppT);

		//printf("Flow %d upper threshold: %ld\n", i, (int) round(uppT));
	}
	return upperThresholds;
}

t_list * singleSimulation(t_array * currentPaths, t_array * apArray) {
	t_list * combinations = listNew();
	t_array * linksArray = arrayNew(arrayLength(currentPaths));
	for (int j = 0; j < arrayLength(currentPaths); j++) {
		int sta = (int) arrayGet(arrayGet(currentPaths,j),0);
		int ap = (int) arrayGet(arrayGet(currentPaths,j),1);
		for (int k = 0; k < arrayLength(apArray); k++) {
			//printf("STA: %d - AP: %d - APARRAYAP: %d\n", sta, ap, (int) arrayGet(arrayGet(apArray,k),0));
			if(ap == (int) arrayGet(arrayGet(apArray,k),0)){
				t_array * link = arrayNew(3);
				arraySet(link, 0, sta);
				arraySet(link, 1, ap);
				arraySet(link, 2, arrayGet(arrayGet(apArray, k),1));
				arraySet(linksArray, j, link);
			}
		}
	}
	listAdd(combinations, linksArray);
}

void processConflicts(t_array * changed_indexes, t_list * prev_conflicts, t_list * new_conflicts){
	for (int sta = listBegin(prev_conflicts); sta; sta = listNext(prev_conflicts)) {
		arraySet(changed_indexes, sta-1, 1);
	}
	for (int sta = listBegin(new_conflicts); sta; sta = listNext(new_conflicts)) {
		arraySet(changed_indexes, sta-1, 1);
	}
}

t_array * subArray(t_array * array, t_array * changed_indexes){
	int arrSize = 0;
	for (int j = 0; j < arrayLength(changed_indexes); j++) {
		if(arrayGet(changed_indexes,j) == 1) arrSize++;
	}
	t_array * arr = arrayNew(arrSize);
	int aux = 0;
	for (int j = 0; j < arrayLength(changed_indexes); j++) {
		if(arrayGet(changed_indexes,j) == 1){
			arraySet(arr, aux, arrayGet(array, j));
			aux++;
		}
	}
	return arr;
}

int checkWhichLinkHasChanged(t_array * prev_combination, t_array * combination){
	for (int j = 0; j < arrayLength(combination); j++) {
		int dst = (int) arrayGet(arrayGet(combination, j), 1);
		int p_dst = (int) arrayGet(arrayGet(prev_combination, j), 1);
		if(dst != p_dst){
			return j;
		}
	}
	return -1;
}

void updateSTAAssociation(t_graph * graph, t_sgraph * summationGraph, t_array * combination, int changedIndex, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations){
	int src = (int) arrayGet(arrayGet(combination, changedIndex), 0);
	int dst = (int) arrayGet(arrayGet(combination, changedIndex), 1);
	int ch = (int) arrayGet(arrayGet(combination, changedIndex), 2);
	if(linksParameters[src][dst]->zvalue < 0){
		calculateLinkParameters(graph, src, dst, (int) arrayGet(packetSizes, changedIndex), (int) arrayGet(txDurations, changedIndex), linksParameters);
	}
	sGraphChangeAssociation(graph, summationGraph, changedIndex, dst, ch, linksParameters);
}

int main(int argc, char ** argv) {

	int enableAfter = 1;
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
	t_list * psizes;
	t_array * packetSizes;
	int * currentPacketSize;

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

	graph = parserParse(argv[1], & stas, & aps, & parsedPathList, & flt, & ftx, & psizes);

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

	printAllCombinations(graph, allCombinations);

	printf("%d combinations were generated for %d stations and %d APs.\n", listLength(allCombinations), arrayLength(staArray), arrayLength(apArray));
	
	//exit(0);

	currentPaths = arrayNew(listLength(parsedPathList));

	flowTimes = arrayNew(listLength(flt));
	listBegin(flt);

	txDurations = arrayNew(listLength(ftx));
	listBegin(ftx);

	packetSizes = arrayNew(listLength(psizes));
	listBegin(psizes);

	i = 0;

	for (parsedPath = listBegin(parsedPathList); parsedPath; parsedPath = listNext(parsedPathList)) {

		currentFlt = listCurrent(flt);
		arraySet(flowTimes, i, (void *) ((unsigned long) (* currentFlt))); // atribui o intevalo do fluxo

		currentTxTime = listCurrent(ftx);
		arraySet(txDurations, i, (void *) ((unsigned long) (* currentTxTime))); // atribui o tempo de transmissao de um frame

		currentPacketSize = listCurrent(psizes);
		arraySet(packetSizes, i, (void *) ((unsigned long) (* currentPacketSize))); // atribui o tamanho do pacote

		j = 0;
		newPath = arrayNew(listLength(parsedPath));
		for (currentNode = listBegin(parsedPath); currentNode; currentNode = listNext(parsedPath)) {
			arraySet(newPath, j++, (void *) ((unsigned long) (* currentNode)));
		}

		listFreeWithData(parsedPath);
		arraySet(currentPaths, i++, newPath);
		listNext(flt);
		listNext(ftx);
		listNext(psizes);
	}
	listFreeWithData(flt);
	free(flt);
	listFreeWithData(ftx);
	free(ftx);
	listFreeWithData(psizes);
	free(psizes);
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

	//allCombinations = singleSimulation(currentPaths, apArray); //ENABLE TO RUN ONLY ONE SIMULATION, WITHOUT COMBINING

	t_array * bestCombination;
	float bestThroughput = 0;
	t_array * combination;
	float * bestFlows;
	MALLOC(bestFlows, sizeof(float) * arrayLength(flowTimes));

	int threshold_violations = 0;
	int prunnedCombinations = 0;

	t_link_params *** linksParameters;
	MALLOC(linksParameters, graphSize(graph) * sizeof(t_link_params **));

	for (int i = 0; i < graphSize(graph); i++) {
		MALLOC(linksParameters[i], graphSize(graph) * sizeof(t_link_params *));
		for (int j = 0; j < graphSize(graph); j++) {
			MALLOC(linksParameters[i][j], 2 * sizeof(t_link_params));
			linksParameters[i][j]->zvalue = -1;
		}
	}

	double time_spent_sgraph = 0, time_spent_recalculation = 0, time_spent_after = 0;

	t_sgraph * summationGraph = sGraphNew(staArray);

	t_array * changed_indexes = arrayNew(arrayLength(staArray));
	t_list * previous_conflicts, * new_conflicts;
	t_array * changed_associations;

	int iterationNum = 0;
	t_array * previous_combination;
	for (combination = listBegin(allCombinations); combination; combination = listNext(allCombinations)) { 

		iterationNum++;
		printf("Trying combination %d...\n", iterationNum);

		printCombination(graph, combination);

		// S-Graph
		clock_t begin = clock();
		if(iterationNum < 2){
			for (int j = 0; j < arrayLength(combination); j++) {
				int src = (int) arrayGet(arrayGet(combination, j), 0);
				int dst = (int) arrayGet(arrayGet(combination, j), 1);
				int ch = (int) arrayGet(arrayGet(combination, j), 2);
				if(linksParameters[src][dst]->zvalue < 0){
					calculateLinkParameters(graph, src, dst, (int) arrayGet(packetSizes, j), (int) arrayGet(txDurations, j), linksParameters);
				}
				sGraphChangeAssociation(graph, summationGraph, j, dst, ch, linksParameters);
			}
		} else {
			int index = checkWhichLinkHasChanged(previous_combination, combination);
			previous_conflicts = sGraphGetNeighbors(summationGraph, index);
			int src = (int) arrayGet(arrayGet(combination, index), 0);
			int dst = (int) arrayGet(arrayGet(combination, index), 1);
			int ch = (int) arrayGet(arrayGet(combination, index), 2);
			if(linksParameters[src][dst]->zvalue < 0){
				calculateLinkParameters(graph, src, dst, (int) arrayGet(packetSizes, index), (int) arrayGet(txDurations, index), linksParameters);
			}
			sGraphChangeAssociation(graph, summationGraph, index, dst, ch, linksParameters);
		}
		clock_t end = clock();
		time_spent_sgraph += (double)(end - begin) / CLOCKS_PER_SEC;
		//printf("TIME SPENT SGRAPH: %lf\n",time_spent_sgraph);

		new_conflicts = sGraphGetNeighbors(summationGraph, index);

		begin = clock();
		
		//Recalculating everything
		disableLinksInDifferentChannels(graph, combination);

		t_array * paths;

		paths = buildPaths(combination);
		
		int * upThresholds = calculateUpperThresholds(graph, paths, arrayLength(staArray) + arrayLength(apArray), txDurations, packetSizes);
		end = clock();
		time_spent_recalculation += (double)(end - begin) / CLOCKS_PER_SEC;
		//printf("TIME SPENT RECALC: %lf\n",time_spent_recalculation);

		float combinationThreshold = 0;
		for (int z = 0; z < arrayLength(flowTimes); z++) {
			combinationThreshold += ((int) upThresholds[z])/1000000.0;
			float expT = sGraphGetSTAExpectedThroughput(summationGraph, z, linksParameters);
			printf("OLD Threshold function %d - %f vs. NEW: %f\n", z, ((int) upThresholds[z])/1000000.0, expT);
		}

		//if(iterationNum > 1){
			//processConflicts(changed_indexes, previous_conflicts, new_conflicts);
			//paths = subArray(paths, changed_indexes);
		//}

		//exit(0);
		if(enableAfter){
		//if(combinationThreshold > bestThroughput){
			//graphPrint(graph);
			//exit(0);
			begin = clock();
			r = simulationSimulate(graph, paths, flowTimes, txDurations);
			end = clock();
			time_spent_after += (double)(end - begin) / CLOCKS_PER_SEC;
			//printf("TIME SPENT AFTER: %lf\n",time_spent_after);

			float aggregatedThroughput = 0;
			for (j = 0; j < i; j++) {
				double rate = ((int) arrayGet(packetSizes, j)) / (r->meanIntervalPerFlow[j] * ((int) arrayGet(txDurations, j))) * GRAPH_MULTIPLIER; // Packet Size / (interval * txDuration) * MULTIPLICATION FACTOR
				float threshold = ((int) upThresholds[j])/1000000.0;
				printf("Flow %d - Cost: %f | Upper Threshold: %f\n", j, rate, threshold);
				//if(rate > threshold){
				//	threshold_violations++;
				//	printf("Cost above threshold! Violations: %d\n", threshold_violations);
					//exit(-1);
				//}
				aggregatedThroughput += rate;
			}

			printf("Combination Aggregated Cost: %f , Aggregated Threshold: %f\n", aggregatedThroughput, combinationThreshold);
			
			if (aggregatedThroughput > combinationThreshold){
				printf("Total Cost above threshold! Violations: %d\n", threshold_violations);
				//exit(-1);
				threshold_violations++;
			}

			if(aggregatedThroughput > bestThroughput){
				bestThroughput = aggregatedThroughput;
				bestCombination = combination;
				for (j = 0; j < i; j++) {
					bestFlows[j] = ((int) arrayGet(packetSizes, j)) / (r->meanIntervalPerFlow[j] * ((int) arrayGet(txDurations, j))) * GRAPH_MULTIPLIER;
				}
			}
			//exit(0);

			freeReturn(r);
			free(r);
		//} else {
		//	prunnedCombinations++;
		//	printf("Combination Prunned! Thresh: %f vs Best: %f - Total prunned: %d\n", combinationThreshold, bestThroughput, prunnedCombinations);
		//}
		}

		previous_combination = combination;
		
		freeArrayWithArray(paths);
		free(paths);
		graphReenableAll(graph);
		//printf("Restored Graph:");
		//graphPrint(graph);
	}

	printf("TOTAL TIME SPENT S-GRAPH: %lf\n",time_spent_sgraph);
	printf("TOTAL TIME SPENT RECALC: %lf\n",time_spent_recalculation);
	printf("TOTAL TIME SPENT AFTER: %lf\n",time_spent_after);

	if (enableAfter) {
		printf("Best combination:\n");
		printCombination(graph, bestCombination);
		printf("Best intervals:\n");
		for (j = 0; j < i; j++) {
			printf("Flow %d cost: %.2f\n", j, bestFlows[j]);
		}
		printf("Best aggregated throughput: %f\n", bestThroughput);
	}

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
	sGraphFree(summationGraph);
	free(summationGraph);
	return(0);
}

