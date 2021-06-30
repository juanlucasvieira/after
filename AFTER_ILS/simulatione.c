#define _ISOC99_SOURCE
#include <math.h>
#include <string.h>


//#include <sys/times.h>

#include "simulation.h"
#include "memory.h"
#include "list.h"
#include "graph.h"
#include "array.h"
#include "stack.h"
#include "state.h"

typedef struct {

	t_list ** packets;
	t_list * activeNodes;
	int numberOfNodes;
	int queueLimit;
} t_queues;

typedef struct {
	int id;
	int flow;
	t_weight initialTime;
	int currentHop;
	t_weight ETA;
	int lastIteration;
} t_packet;

int simulationConflictNodeIndex(int * linkIndexBase, int pathIndex, int linkIndex) {
	//printf("Flow: %d, Hop: %d, linkIndexBase: %d [",pathIndex,linkIndex,linkIndexBase[pathIndex]);
	for (int i = 0; i < arrayLength(linkIndexBase); i++) {
		//	printf("%d,",linkIndexBase[i]);
	}
	//printf("] %d\n",linkIndexBase[pathIndex] + linkIndex);
	return(linkIndexBase[pathIndex] + linkIndex);
}

t_queues * queuesNew(int numberOfNodes, int queueLimit) {

	t_queues * queues;

	MALLOC(queues, sizeof(t_queues));
	MALLOC(queues->packets, numberOfNodes * sizeof(t_list *));
	memset(queues->packets, 0, numberOfNodes * sizeof(t_list *));

	queues->activeNodes = listNew();

	queues->numberOfNodes = numberOfNodes;
	queues->queueLimit = queueLimit;

	return(queues);
}

void queuesAddNode(t_queues * queues, unsigned long node) {

	if (queues->packets[node]) return;

	queues->packets[node] = listNew();
	/*
	 * Avoid 0, as it would be confusing with NULL (end of list).
	 */
	listAdd(queues->activeNodes, (void *) (node + 1));
}

void queuesAddPaths(t_queues * queues, t_array * paths) {

	int numberOfPaths, numberOfNodes;
	int i, j;
	t_array * path;

	numberOfPaths = arrayLength(paths);

	for (i = 0; i < numberOfPaths; i++) {

		path = arrayGet(paths, i);
		numberOfNodes = arrayLength(path) - 1;

		for (j = 0; j < numberOfNodes; j++) {

			queuesAddNode(queues, (unsigned long) arrayGet(path, j));
		}
	}
}

void queuesFree(t_queues * queues) {

	unsigned long i;

	for (i = (unsigned long) listBegin(queues->activeNodes);
		i; i = (unsigned long) listNext(queues->activeNodes)) {

		listFreeWithData(queues->packets[i-1]);
		free(queues->packets[i-1]);
	}
	free(queues->packets);
	listFree(queues->activeNodes);
	free(queues->activeNodes);
}

int queuesSize(t_queues * queues, int node) {

	return(listLength(queues->packets[node]));
}

t_packet * queuesFirst(t_queues * queues, int node) {

	return(listBegin(queues->packets[node]));
}

void queuesAddPacket(t_queues * queues, t_packet * packet, int node) {

	t_packet * last;

	if (listLength(queues->packets[node]) == queues->queueLimit) {

		for (last = listEnd(queues->packets[node]); last; last = listPrev(queues->packets[node])) {

			if (last->currentHop) {

				listDelCurrent(queues->packets[node]);
				free(last);
				break ;
			}
		}

		listDelLastWithData(queues->packets[node]);
	}

	listAdd(queues->packets[node], packet);
}

void queuesDelPacket(t_queues * queues, t_packet * packet, int node) {

	listDel(queues->packets[node], packet);
}

t_list * queuesNodeQueue(t_queues * queues, int node) {

	return(queues->packets[node]);
}

/*
 * TODO: this function assumes that:
 * 1) Only deterministic coding is possible, meaning only two packets can 
 * be coded together.
 * This condition can be overcome by inserting a heavier processing.
 */
t_packet * queuesFindCodingPartner(t_graph * graph, t_queues * queues, t_packet * packet, t_array * paths, int node,
									t_array * blockedLinks, t_array * priorityBlockedLinks, 
									int * linkIndexBase) {
//return(NULL);
	t_packet * p;
	t_list * nodeQueue;
	unsigned long prevHopP1, prevHopP2, nextHopP1, nextHopP2;
//printf("Trying to find coding partner at node %d\n", node);
	if (packet->currentHop == 0) return(NULL);
//printf("Current hop is not 0. Continuing...\n");
	prevHopP1 = (unsigned long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);
	nextHopP1 = (unsigned long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop + 1);

	nodeQueue = queues->packets[node];
	for (p = listBegin(nodeQueue); p; p = listNext(nodeQueue)) {
//printf("Evaluating packet %p\n", p);
		if (p == packet) continue ;

//printf("Not equal to current packet\n");
		if (p->currentHop == 0) continue ;
//printf("Not in its first hop\n");

		prevHopP2 = (unsigned long) arrayGet(arrayGet(paths, p->flow), p->currentHop - 1);
		if (prevHopP2 != nextHopP1 && graphGetCost(graph, prevHopP2, nextHopP1) > 1.0 / 0.8) continue ;
//printf("Previous hop match 1\n");

		nextHopP2 = (unsigned long) arrayGet(arrayGet(paths, p->flow), p->currentHop + 1);
		if (prevHopP1 != nextHopP2 && graphGetCost(graph, prevHopP1, nextHopP2) > 1.0 / 0.8) continue ;
//printf("Previous hop match 2\n");

		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, p->flow, p->currentHop))) continue ;
//printf("Packet is not blocked\n");

		if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, p->flow, p->currentHop))) continue ;
//printf("Packet is not priority blocked\n");

		return(p);
	}

	return(NULL);
}

t_graph * simulationConflictGraph(t_graph * graph, t_array * paths, int * linkIndexBase) {

	t_graph * conflict;
	t_array * path1, * path2;
	int numberOfLinks;
	int i, j, k, l;
	long head1, head2, tail1, tail2;

	numberOfLinks = 0;
	for (i = 0; i < arrayLength(paths); i++) {

		path1 = arrayGet(paths, i);
		linkIndexBase[i] = numberOfLinks;
		numberOfLinks += (arrayLength(path1) - 1);
		printf("linkIndexBase[%d]:%d\n",i,linkIndexBase[i]);
	}

	conflict = graphNew(numberOfLinks);

	for (i = 0; i < arrayLength(paths); i++) {

		path1 = arrayGet(paths, i);
		//printf("Path1 %d: [", i);
		for (j = 0; j < arrayLength(path1) - 1; j++) {

			head1 = (long) arrayGet(path1, j);
			tail1 = (long) arrayGet(path1, j+1);
			//printf("%d<->%d,",head1,tail1);
			for (k = i; k < arrayLength(paths); k++) {
				//printf("Path2 %d: [", i);
				path2 = arrayGet(paths, k);
				for (l = (k == i) ? j : 0; l < arrayLength(path2) - 1; l++) {

					head2 = (long) arrayGet(path2, l);
					tail2 = (long) arrayGet(path2, l+1);
					//printf("%d<->%d,",head2,tail2);
					if (graphGetCost(graph, head1, head2) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
					else if (graphGetCost(graph, head2, head1) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
//					else if (graphGetCost(graph, tail1, head2) < GRAPH_INFINITY) {
					else if (graphGetCost(graph, head2, tail1) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
					else if (graphGetCost(graph, head1, tail2) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
				}
				//printf("]\n");
			}
		}
		//printf("]\n");
	}

//printf("Conflict graph:\n\n");
//graphPrint(conflict);
	return(conflict);
}

#define STATE_HASH_SIZE		1024

void printPaths(t_array * paths) {

	t_array * path;
	int i, j;

	printf("Simulating with %d paths:\n", arrayLength(paths));
	for (i = 0; i < arrayLength(paths); i++) {

		path = arrayGet(paths, i);
		for (j = 0; j < arrayLength(path) - 1; j++) {
	
			printf("%ld -> ", (long) arrayGet(path, j));
		}
		printf("%ld\n", (long) arrayGet(path, j));
	}
}


t_return * simulationSimulate(t_graph * graph, t_array * paths, t_array * flowTimes) {

	int * linkIndexBase;
	t_graph * conflict;
	t_array * path;
	t_list * neighbors, * nodeQueue;
	t_list * waitingNodes, * onTransmissionPackets;
	t_array * blockedLinks, * priorityBlockedLinks;
	t_packet * newPacket, * packet, * codedPacket;
	t_state * oldState, * state;
	t_stateStorage * stateStorage;
	t_array * deliveredPacketsFlows, * permanentDeliveredPacketsFlows, * permanentSendedPacketsFlows;
	t_array * idPacketFlows, * delayFlows;
	t_weight time, oldTime, delta, oldDelta;
	int i, j;
	int * link;
	long deliveredPackets, oldDeliveredPackets;
	int slots;
	int numberOfFlows;
	long node, lastNode;
	float meanInterval, oldMeanInterval, meanTime, meanDelivery;
	float * meanDeliveryFlows, * oldDeliveredPacketsFlows, * meanSendFlows, * oldSendedPacketsFlows, * meanDelayFlows, * oldDelayFlows;
	t_queues * queues;
	int lookAhead = 1;
	int maxDeliveredPerFlow = 100;
	float alfa = 0.9;
	float * correctionFactors;
	float correctionFactor;
	double tmp;
	int maxFlowsPerNode = 0;
	t_array * flowsPerNode;
	int haveToSaveState;
	int numberOfStates = 0;
	t_array * scheduleFlowTime;
	int scheduleTime;
	t_return * r;
	long countSave = 1, mmcFlowTime = 2631600;

	numberOfFlows = arrayLength(paths);
	
	scheduleFlowTime = arrayNew(numberOfFlows);

	deliveredPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);
	
	idPacketFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(idPacketFlows, i, 0);

	permanentDeliveredPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(permanentDeliveredPacketsFlows, i, 0);
	
	delayFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(delayFlows, i, 0);
	
	permanentSendedPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(permanentSendedPacketsFlows, i, 0);
	
	MALLOC(meanDeliveryFlows, sizeof(float) * numberOfFlows);
	MALLOC(oldDeliveredPacketsFlows, sizeof(float) * numberOfFlows);
	
	MALLOC(meanSendFlows, sizeof(float) * numberOfFlows);
	MALLOC(oldSendedPacketsFlows, sizeof(float) * numberOfFlows);
	
	MALLOC(meanDelayFlows, sizeof(float) * numberOfFlows);
	MALLOC(oldDelayFlows, sizeof(float) * numberOfFlows);
	

	flowsPerNode = arrayNew(graphSize(graph));
	arrayClear(flowsPerNode);
	MALLOC(correctionFactors, sizeof(float) * numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) {
		
		arraySet(scheduleFlowTime,i,arrayGet(flowTimes, i));
		
//printf("%ld ", (long) arrayGet(arrayGet(paths, i), 0));
		correctionFactors[i] = 1;

		node = (long) arrayGet(arrayGet(paths, i), 0);
		arrayInc(flowsPerNode, node);
		if ((long) arrayGet(flowsPerNode, node) > maxFlowsPerNode) maxFlowsPerNode = (long) arrayGet(flowsPerNode, node);

		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {
//printf("%ld ", (long) arrayGet(arrayGet(paths, i), j));
			lastNode = (long) arrayGet(arrayGet(paths, i), j - 1);
			node = (long) arrayGet(arrayGet(paths, i), j);
			tmp = 1 - 100.0/graphGetCost(graph, lastNode, node); // (1 - d_a->b) (i.e., 1 minus delivery prob. of link a->b)
			if (tmp > 0)
				correctionFactors[i] *= (1 - exp(4 * log(tmp)));
			printf("COST: %f,TMP?: %f, Correction Factor: %f\n", (float) graphGetCost(graph, lastNode, node), (float) tmp, correctionFactors[i]);
			arrayInc(flowsPerNode, node);
			if ((long) arrayGet(flowsPerNode, node) > maxFlowsPerNode) maxFlowsPerNode = (long) arrayGet(flowsPerNode, node);
		}
//printf("\n");
//printf("pf[%d]= %.2f\n",i, correctionFactors[i]);
	}

	arrayFree(flowsPerNode);
	free(flowsPerNode);

	/*
	 * Compute conflict graph for the input paths.
	 */
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
	graphPrint(conflict);
	/*
	 * Allocate queueing information.
	 */
	//queues = queuesNew(graphSize(graph), 2 * maxFlowsPerNode);
	queues = queuesNew(graphSize(graph), 2* numberOfFlows);
	queuesAddPaths(queues, paths);

	/*
	 * We'll keep an updated state of the links which 
	 * are currently blocked.
	 */
	blockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedLinks = arrayNew(graphSize(conflict));
	arrayClear(blockedLinks);

	/*
	 * We'll keep track of the states here.
	 */
	stateStorage = stateStorageNew(STATE_HASH_SIZE);
	slots = linkIndexBase[arrayLength(paths) - 1] + arrayLength(arrayGet(paths, arrayLength(paths) - 1)) - 1;

	/*
	 * We'll keep track of the time here.
	 */
	time = 0.0;

	/*
	 * We also keep track of 'delta', the interval
	 * until the next event. Since we don't know
	 * the value beforehand, we must computed.
	 */
	delta = GRAPH_INFINITY;

	/*
	 * Finally, we keep track of the number of
	 * delivered packets.
	 */
	deliveredPackets = 0;

	/*
	 * We'll have a list for nodes waiting to 
	 * transmit and a list for packets on transmission.
	 */
	waitingNodes = listNew();
	onTransmissionPackets = listNew();

	/*
	 * Build an initial state.
	 */
	state = stateNew(slots);
	
	
	/* Return */
	MALLOC(r, sizeof(t_return));
	MALLOC(r->meanIntervalFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->packetsLossFlows, sizeof(float) * numberOfFlows);
	MALLOC(r->delayFlows, sizeof(float) * numberOfFlows);

	/*
	 * Initialization: iterate through all flows and put
	 * their first packets either on flow or on buffer.
	 */
	for (i = 0; i < numberOfFlows; i++) {

		path = arrayGet(paths, i);

		arrayInc(idPacketFlows, i); 
				
		MALLOC(newPacket, sizeof(t_packet));
		newPacket->id = arrayGet(idPacketFlows, i); 
		newPacket->initialTime = time;
		newPacket->flow = i;
		//printf("createdPackets: Time: %lu Flow %d\n", time, newPacket->flow );
		/*
		 * Is the necessary link blocked?
		 */
		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, i, 0))) {
			printf("Link Blocked: %d - Flow %d - Hop %d\n", simulationConflictNodeIndex(linkIndexBase, i, 0), i, 0); 
				
			/*
			 * Yes, packet stays in hop 0.
			 */
			newPacket->currentHop = 0;

			/*
			 * Add the information about this packet staying on the
			 * buffer to the current state.
			 */
			stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, i, newPacket->currentHop));

			/*
			 * Add the packet to the node's queue.
			 */
			queuesAddPacket(queues, newPacket, (long) arrayGet(path, 0));

			/*
			 * Also add the correspondent node to the 
			 * waitingNodes list,
			 * so that we know this node is disputing
			 * the wireless medium. We only need to do
			 * that if this is the first packet in the
			 * node's buffer (otherwise, the node is 
			 * already in the waitingNodes list).
			 */
			if (queuesSize(queues, (long) arrayGet(path, 0)) == 1)
				listAdd(waitingNodes, (void *) (((long) arrayGet(path, 0)) + 1));
		}
		else {

			/*
			 * No, it is transmitted. We coded that
			 * by saying the packet is in the -1 hop.
			 */
			newPacket->currentHop = -1;
			newPacket->ETA = graphGetCost(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1));

			/*
			 * Update delta, if necessary.
			 */
			if (delta > newPacket->ETA) {

				delta = newPacket->ETA;
			}


			/* Schedule*/
			if(delta > arrayGet(scheduleFlowTime,i)){
				delta = arrayGet(scheduleFlowTime,i);
			}
			
			/*
			 * Block links.
			 */
			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			/*
			 * Add the transmission information to the current state.
			 */
			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, i, 0), newPacket->ETA);

			/*
			 * Also add it to the onTransmissionPackets list,
			 * so that we know this packet is disputing
			 * the wireless medium.
			 */
			listAdd(onTransmissionPackets, newPacket);

			
		}
	}

	stateSetCurrentTime(state, 0.0);
	stateSetDeliveredPackets(state, 0);
	stateSetDeliveredPacketsFlows(state, permanentDeliveredPacketsFlows);
	stateSetSendedPacketsFlows(state, permanentSendedPacketsFlows);
	stateSetDelayFlows(state, delayFlows);
//printf("At " WEIGHT_FORMAT ":", time);
//statePrint(state);
	stateLookupAndStore(state, stateStorage);
	numberOfStates++;




	
	/*
	 * Main loop:
	 * 1) Loop through the packets of the onTransmissionPackets,
	 * updating the remaining transmission time and updating delta.
	 * If the new ETA is 0, handle the packet arrival.
	 * 2) Loop through the waitingNodes list trying to 
	 * transmit each packet and (possibly) updating delta.
	 */
	while(1) {

		haveToSaveState = 0;

		/*
		 * Clear some variables.
		 */
		state = stateNew(slots);
		arrayClear(priorityBlockedLinks);

		/*
		 * Update time variables.
		 */
		time += delta;
		oldDelta = delta;
		delta = GRAPH_INFINITY;

		for (packet = listBegin(onTransmissionPackets); packet; packet = listNext(onTransmissionPackets)) {

			packet->ETA -= oldDelta;

			if (packet->ETA <= 0) {
				
				//printf("listTransmit. packet %d %d %d\n", packet->flow, packet->currentHop, arrayLength(arrayGet(paths, packet->flow)) - 1 );
				
				/*
				 * This packet has just arrived at its
				 * next hop. Fix the fields.
				 */
				packet->currentHop *= -1;

				/*
				 * Unblock (or at least decrease its
				 * contribution) the links previous
				 * blocked.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop - 1));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayDec(blockedLinks, * link);
				}

				/*
				 * Remove the packet from the onTransmissionPackets list.
				 */
				listDelCurrent(onTransmissionPackets);
#ifdef OLD
				/*
				 * Did the packet just used the first hop?
				 */
				if (packet->currentHop == 1) {

					/*
					 * Yes, it means we have to place a new 
					 * packet competing for the first link.
					 

					MALLOC(newPacket, sizeof(t_packet));
					newPacket->initialTime = time;
					newPacket->currentHop = 0;
					newPacket->flow = packet->flow;
					queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					if (queuesSize(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0)) == 1)
						listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), 0)) + 1));
				*/
				}
#endif
				/*
				 * Has the packet arrived in its final
				 * destination?
				 */
				if (packet->currentHop == arrayLength(arrayGet(paths, packet->flow)) - 1) {
					
					//printf("---------------------------------------deliveredPacket: Time: %d, Flow %d\n",time, packet->flow);
					
					
					
					/* calcula taxa de entrega para cada fluxo.
					if((int) arrayGet(r->delivery,packet->flow)>0 && (int) arrayGet(r->time,packet->flow)>0){
						arraySet(r->time, packet->flow, (int) time - (int) arrayGet(r->time,packet->flow));
						arraySet(r->delivery, packet->flow,  (int) arrayGet(r->delivery,packet->flow) +1);
						arraySet(r->flow, packet->flow, (int) arrayGet(r->time,packet->flow) / ((int) arrayGet(r->delivery,packet->flow)));
					}else{
						arraySet(r->time, packet->flow, (int) time);
						arraySet(r->delivery, packet->flow, 1);
						arraySet(r->flow, packet->flow, (int) arrayGet(r->time,packet->flow) / ((int) arrayGet(r->delivery,packet->flow)));
					}
					*/
					//arrayInc(r->delivery, packet->flow);
					
					
					/*
					 * Yes. Update the number of delivered packets and
					 * free the packet.
					 */
//printf("Packet just delivered for flow %d\n", packet->flow);
//printf("Packet just delivered for flow %d - %ld %ld %ld %ld\n", packet->flow, time, packet->initialTime, time - packet->initialTime, (long) arrayGet(delayPacketsFlows,packet->flow) + (time - packet->initialTime));
					arrayInc(permanentDeliveredPacketsFlows, packet->flow);
					arrayInc(deliveredPacketsFlows, packet->flow);
					arraySet(permanentSendedPacketsFlows, packet->flow, packet->id);
					arraySet(delayFlows, packet->flow, (long)arrayGet(delayFlows,packet->flow) + (time - packet->initialTime)  );

					
					
					
					
					free(packet);
					deliveredPackets++;
				}
				else {

					/*
					 * Add the packet to the node's queue and the node to
					 * the waitingNodes list (if it is not already there).
					 */
					queuesAddPacket(queues, packet, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
					if (queuesSize(queues, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) == 1)
						listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));
				}
			}
			else {

				/*
				 * This packet continues to be transmited.
				 * Update delta, if necessary.
				 */
				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
			}
		}
		
		
		
		
		/*
		 * Schedule */	
		// printf("Time %ld, OldDelta %ld\n", time, oldDelta);
			 for (i = 0; i < numberOfFlows; i++) {
					
					scheduleTime = arrayGet(scheduleFlowTime,i) - oldDelta;
					
					if(scheduleTime <= 0){
					
					
					
						arrayInc(idPacketFlows, i); 
				
						MALLOC(newPacket, sizeof(t_packet));
						newPacket->id = arrayGet(idPacketFlows, i); 
						newPacket->initialTime = time;
						newPacket->currentHop = 0;
						newPacket->flow = i;
						//printf("createdPackets: Time: %lu Flow %d\n", time, newPacket->flow );
						queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
						if (queuesSize(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0)) == 1)
							listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), 0)) + 1));
						arraySet(scheduleFlowTime,i,arrayGet(flowTimes, i));	
					
					}else{
						arraySet(scheduleFlowTime,i, scheduleTime);
						
					
					}
					
					if(delta> arrayGet(scheduleFlowTime,i)){
						delta = arrayGet(scheduleFlowTime,i);
						//printf("2.delta %d\n", delta);
					}		
			
			}
		
		
		
		
		
		

		/*
		 * Now we loop through the list of the waiting nodes
		 * to see if we can transmit their packets.
		 */
		lastNode = (long) listEnd(waitingNodes) - 1;

		for (node = (long) listBegin(waitingNodes); node; node = (long) listNext(waitingNodes)) {

			/*
			 * Node is stored as node + 1 to avoid NULL values.
			 */
			node--;
//			printf("Node %d\n", node);
			/* 
			 * Always take the first packet of the node's buffer.
			 */
			packet = queuesFirst(queues, node);

			/*
			 * Is the necessary link blocked?
			 */
			if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {
				printf("Waiting Node Link Blocked: %d - Flow %d - Hop %d\n", simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->flow, packet->currentHop); 
				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				/*
				 * If the node has packets waiting on its buffers,
				 * we must add that information to the state.
				 */

				nodeQueue = queuesNodeQueue(queues, node);
				printf("Node %d has %d packets in its queue\n", node, listLength(nodeQueue));
				for (packet = listBegin(nodeQueue); packet; packet = listNext(nodeQueue)) 
					stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
//printf("Here at line %d: ", __LINE__);
//statePrint(state);	
				if (node == lastNode) break ;

				continue ;
			}

			/*
			 * is the link priority blocked?
			 */
			if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {
				printf("Priority Link Blocked: %d - Flow %d - Hop %d\n", simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->flow, packet->currentHop); 
				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				/*
				 * If the node has packets waiting on its buffers,
				 * we must add that information to the state.
				 */

				nodeQueue = queuesNodeQueue(queues, node);
				for (packet = listBegin(nodeQueue); packet; packet = listNext(nodeQueue)) 
					stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
//printf("Here at line %d: ", __LINE__);
//statePrint(state);	
				if (node == lastNode) break ;

				continue ;
			}

			/*
			 * If we got here, the link is not blocked in any way. Transmit the packet.
			 * See if there is a coding partner.
			 */
			path = arrayGet(paths, packet->flow);
			codedPacket = queuesFindCodingPartner(graph, queues, packet, paths,
					(unsigned long) arrayGet(path, packet->currentHop),
					blockedLinks, priorityBlockedLinks, linkIndexBase);
//codedPacket = NULL;
			/*
			 * Take packet out of the node's buffer.
			 */
			queuesDelPacket(queues, packet, (unsigned long) arrayGet(path, packet->currentHop));

			/*
			 * Block links.
			 */

			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			/*
			 * Packet is going to be transmitted. Check if this is the first link
			 * of the first flow, in which case, we have to save this state.
			 */
			
			/* Schedule (time MMC)*/
			
			//if (packet->currentHop == 0 && packet->flow == 0 && time>= mmcFlowTime*countSave){ 
			if (packet->currentHop == 0 && packet->flow == 0){ 
			//if (packet->currentHop == 0){ 
				//printf("needsave\n");
				haveToSaveState = 1;
				countSave++;
			}

			/*
			 * Update hop and ETA.
			 */

			packet->ETA = graphGetCost(graph,
					(long) arrayGet(path, packet->currentHop),
					(long) arrayGet(path, packet->currentHop + 1));
			packet->currentHop = -(packet->currentHop + 1);

			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
			//printf("time %.2f: transmiting packet between %d and %d\n", time, (long) arrayGet(path, -packet->currentHop - 1), (long) arrayGet(path, -packet->currentHop ));
			printf(">>> flow %d - transmitting packet between %d and %d\n", packet->flow, (long) arrayGet(path, -packet->currentHop - 1), (long) arrayGet(path, -packet->currentHop ));
			/*
			 * Move the packet to 
			 * the onTransmission list.
			 * Remove the node from the waitingNodes list.
			 */
			listAdd(onTransmissionPackets, packet);
			listDelCurrent(waitingNodes);

			/*
			 * Update delta, if necessary.
			 */
			if (delta > packet->ETA) {

				delta = packet->ETA;
			}

			/*
			 * If there is a coding partner, do the same with it.
			 */
			if (codedPacket) {

				packet = codedPacket;
				path = arrayGet(paths, packet->flow);
				queuesDelPacket(queues, packet, (unsigned long) arrayGet(path, packet->currentHop));

				/*
				 * Block links.
				 */

				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(blockedLinks, * link);
				}

				/*
				 * Update hop and ETA.
				 */

				packet->ETA = graphGetCost(graph,
						(long) arrayGet(path, packet->currentHop),
						(long) arrayGet(path, packet->currentHop + 1));
				packet->currentHop = -(packet->currentHop + 1);

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
				
				/*
				 * Move the packet to 
				 * the onTransmission list.
				 */
				listAdd(onTransmissionPackets, packet);

				/*
				 * Update delta, if necessary.
				 */
				if (delta > packet->ETA) {

					delta = packet->ETA;
				}
			}

			if (packet->currentHop == -1) {
				/*

				MALLOC(newPacket, sizeof(t_packet));
				newPacket->initialTime = time;
				newPacket->currentHop = 0;
				newPacket->flow = packet->flow;
				queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
				*/
			}

			/* 
			 * If the queue of the node is not empty,
			 * the node still wants to transmit and
			 * now it should wait at the end of the 
			 * list.
			 */
			if (queuesSize(queues, node) > 0) {

				listAdd(waitingNodes, (void *) (node + 1));

				/*
				 * If the node has packets waiting on its buffers,
				 * we must add that information to the state.
				 */

				nodeQueue = queuesNodeQueue(queues, node);
				for (packet = listBegin(nodeQueue); packet; packet = listNext(nodeQueue)) 
					stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
//printf("Here at line %d: ", __LINE__);
//statePrint(state);
			}

			if (node == lastNode) break ;
		}
//haveToSaveState = 1;
		if (haveToSaveState) {

			stateSetCurrentTime(state, time);
			stateSetDeliveredPackets(state, deliveredPackets);
			stateSetDeliveredPacketsFlows(state, permanentDeliveredPacketsFlows);
			stateSetSendedPacketsFlows(state, permanentSendedPacketsFlows);
			stateSetDelayFlows(state, delayFlows);
//if (time > 10000){
//printf(WEIGHT_FORMAT "(%d) ", time, deliveredPackets);		
//fflush(stdout);
//break ;
//}
//printf("At " WEIGHT_FORMAT ":", time);
//statePrint(state);
			printf("Saving state Hash:%d. Time:%d\n", state->hash, state->currentTime);
			oldState = stateLookupAndStore(state, stateStorage);
			
			if (oldState != NULL) {
printf("Found perfect solution\n");
				correctionFactor = 0;
				for (i = 0; i < numberOfFlows; i++) {
//printf("correctionFactors[%d] = %f\n", i, correctionFactors[i]);
					correctionFactor += correctionFactors[i] * (long) arrayGet(permanentDeliveredPacketsFlows, i);
				}
				if (deliveredPackets) {

					correctionFactor /= deliveredPackets;
//printf("CorrectionFactor = %f\n", correctionFactor);
					double deliveredPacketsBetweenStates = (correctionFactor * ((float) (stateGetDeliveredPackets(state) - stateGetDeliveredPackets(oldState))));
					
					
					for (int f = 0; f < numberOfFlows; f++){ 
						double deliveredPacketsFlowsBetweenStates = (correctionFactors[f] * ((float) (arrayGet(stateGetDeliveredPacketsFlows(state),f) - arrayGet(stateGetDeliveredPacketsFlows(oldState),f))));
						long sendedPacketsFlowsBetweenStates = 	(long) (arrayGet(stateGetSendedPacketsFlows(state),f) - arrayGet(stateGetSendedPacketsFlows(oldState),f));
						
						double packetsLossFlows = 1- deliveredPacketsFlowsBetweenStates/sendedPacketsFlowsBetweenStates;
						
						
						//printf("lossPacketsFlowsBetweenStates = %d ,  deliveredPacketsFlowsBetweenStates = %f\n", lossPacketsFlowsBetweenStates, deliveredPacketsFlowsBetweenStates);
//if (deliveredPacketsFlowsBetweenStates<0) printf("deliveredPacketsFlowsBetweenStates = %f\n", deliveredPacketsFlowsBetweenStates);
						printf("Flow %d, deliveredPacketsFlowsBetweenStates = %f\n", f, deliveredPacketsFlowsBetweenStates);
						if (deliveredPacketsFlowsBetweenStates != 0){
							r->meanIntervalFlow[f] = ((float) (stateGetCurrentTime(state) - stateGetCurrentTime(oldState))) / deliveredPacketsFlowsBetweenStates;
							r->packetsLossFlows[f] = 100* packetsLossFlows;
							r->delayFlows[f]=(long) (arrayGet(stateGetDelayFlows(state),f) - arrayGet(stateGetDelayFlows(oldState),f))/deliveredPacketsFlowsBetweenStates;

							//printf("Current STATE Time: %f\n", (float) stateGetCurrentTime(state));
							//printf("Last saved STATE Time: %f\n", (float) stateGetCurrentTime(oldState));

							printf("sendedPacketsFlowsBetweenStates = %ld (%ld-%ld)\n", sendedPacketsFlowsBetweenStates, (long) arrayGet(stateGetSendedPacketsFlows(state),f), (long)arrayGet(stateGetSendedPacketsFlows(oldState),f));
							printf("deliveredPacketsFlowsBetweenStates = %f (%ld-%ld)\n", deliveredPacketsFlowsBetweenStates, (long) arrayGet(stateGetDeliveredPacketsFlows(state),f), (long)arrayGet(stateGetDeliveredPacketsFlows(oldState),f));
							printf("TimeBetweenStates = %.1f (%.1f - %.1f)\n", ((float) (stateGetCurrentTime(state) - stateGetCurrentTime(oldState))), (float) stateGetCurrentTime(state), (float)stateGetCurrentTime(oldState));

							
							//printf("delay %ld %ld\n", (long)arrayGet(stateGetDelayFlows(state),f), (long)arrayGet(stateGetDelayFlows(oldState),f));
							
						}else {

							r->meanIntervalFlow[f] = GRAPH_INFINITY;
							r->packetsLossFlows[f] = 100;
							r->delayFlows[f]=0;
//printf("deliveredPacketsFlowsBetweenStates = %f (%ld-%ld)\n", deliveredPacketsFlowsBetweenStates, (long) arrayGet(stateGetDeliveredPacketsFlows(state),f),(long)arrayGet(stateGetDeliveredPacketsFlows(oldState),f));
							//r->meanIntervalFlow[f] = (float) (time/correctionFactors[f]/(long)arrayGet(permanentDeliveredPacketsFlows, f));
						}
						
//printf("meanIntervalFlow = %f\n", r->meanIntervalFlow[f]);
//printf("meanIntervalFlowPermanent = %f\n",(float) (time/correctionFactors[f]/(long)arrayGet(permanentDeliveredPacketsFlows, f)));

						
						
					}
					
					
					if (deliveredPacketsBetweenStates != 0)
						meanInterval = ((float) (stateGetCurrentTime(state) - stateGetCurrentTime(oldState))) / deliveredPacketsBetweenStates;
					else {

							meanInterval = GRAPH_INFINITY;
					}
				}
				else 
					meanInterval = GRAPH_INFINITY;
				stateFree(state);
				free(state);
//printf("meanInterval = %f -> %f\n", meanInterval * correctionFactor, meanInterval);
				break ;
			}
			
			else {

				numberOfStates++;
				printf("Number of States: %d\n",numberOfStates);
#define MAX_NUMBER_OF_STATES	1000
				if (numberOfStates >= MAX_NUMBER_OF_STATES) {
				
					meanInterval = (float) time / (float) deliveredPackets;
					break ;

				}
			}
			
		}
		else {
			printf("State not saved: ");
			statePrint(state);
			stateFree(state);
			free(state);
		}

		/*
		 * Check if our time constraint has been reached.
		 * (Checks if each flow has delivered at least one packet)
		 */
		for (i = 0; i < numberOfFlows; i++) {
			printf("Flow %d: %d pkts delivered\n",i,(unsigned long) arrayGet(deliveredPacketsFlows, i));
			if ((unsigned long) arrayGet(deliveredPacketsFlows, i) < 1) break ;
		}

		/*Schedule (MMC Time)*/
		//if (i == numberOfFlows && time>= mmcFlowTime*countSave) {
		if (i == numberOfFlows) {	
			
			// Reset 
			for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);
			
			
			
			printf("Closing cicle %d at time %d with %d delivered packets\n", lookAhead, time, deliveredPackets);
			if (lookAhead > 1) {

				meanTime = meanTime * (1 - alfa) + (time - oldTime) * alfa;
				meanDelivery = meanDelivery * (1 - alfa) + (deliveredPackets - oldDeliveredPackets) * alfa;
//printf("Diff cicle: time %ld | delivered packets %ld\n", time - oldTime, deliveredPackets - oldDeliveredPackets);
//printf("Mean cicle: time %f | delivered packets %f\n", meanTime, meanDelivery);
				
				for (int f = 0; f < numberOfFlows; f++) {
					meanDeliveryFlows[f] = meanDeliveryFlows[f] * (1 - alfa) + ((long)arrayGet(permanentDeliveredPacketsFlows,f) - oldDeliveredPacketsFlows[f]) * alfa;
					meanSendFlows[f] = meanSendFlows[f] * (1 - alfa) + ((long)arrayGet(permanentSendedPacketsFlows,f) - oldSendedPacketsFlows[f]) * alfa;
					meanDelayFlows[f] = meanDelayFlows[f] + ((long)arrayGet(delayFlows,f) - oldDelayFlows[f]);
					
				}
			
			}
			else {

				meanTime = time;
				meanDelivery = deliveredPackets;
				
				for (int f = 0; f < numberOfFlows; f++) {
					meanDeliveryFlows[f] = (long)arrayGet(permanentDeliveredPacketsFlows,f);
					meanSendFlows[f] = (long)arrayGet(permanentSendedPacketsFlows,f);
					meanDelayFlows[f] =(long)arrayGet(delayFlows,f);
				}
			}
			
			
			
			oldTime = time;
			oldDeliveredPackets = deliveredPackets;
			meanInterval = meanTime / meanDelivery; 
			
			for (int f = 0; f < numberOfFlows; f++) {
				oldDeliveredPacketsFlows[f] = (long)arrayGet(permanentDeliveredPacketsFlows,f);	
				oldSendedPacketsFlows[f] = (long)arrayGet(permanentSendedPacketsFlows,f);	
				oldDelayFlows[f] = (long)arrayGet(delayFlows,f);	
				r->meanIntervalFlow[f] =  meanTime / meanDeliveryFlows[f];	
//printf("flow %d meanInterval %f\n", f, r->meanIntervalFlow[f] );	
			}
			
			lookAhead++;
			printf("Lookahead: %d\n",lookAhead);
			if (lookAhead > 50000) {

				if (lookAhead > maxDeliveredPerFlow || (oldMeanInterval / meanInterval > 0.99 && oldMeanInterval / meanInterval < 1.01)) {
//printf("Search for cycle timed-out\n");
					correctionFactor = 0;
					for (i = 0; i < numberOfFlows; i++) {
//printf("correctionFactors[%d] = %f\n", i, correctionFactors[i]);
						correctionFactor += correctionFactors[i] * (long) arrayGet(permanentDeliveredPacketsFlows, i);
						
						
					}
					correctionFactor /= deliveredPackets;
//printf("CorrectionFactor = %f\n", correctionFactor);
//printf("meanInterval = %f -> %f\n", meanInterval, (float) meanInterval / correctionFactor);
					meanInterval /= correctionFactor;
					
					for (int f = 0; f < numberOfFlows; f++) {
						r->meanIntervalFlow[f] /= correctionFactors[f];
						r->packetsLossFlows[f] = 100*(1- (correctionFactors[f]*meanDeliveryFlows[f]) /meanSendFlows[f]);	
						r->delayFlows[f] = meanDelayFlows[f] /meanDeliveryFlows[f];	
					}
					
					break ;
				}

			}

			oldMeanInterval = meanInterval;

		}
		
		
	}


	for (int f = 0; f < numberOfFlows; f++) {

//printf("flow %d -> packetLoss =  %.2f -> delay = %.2f -> troughput = %.2f \n",f+1, (float)100*correctionFactors[f]*(((long)arrayGet(permanentSendedPacketsFlows, f)- (float)((long)arrayGet(permanentDeliveredPacketsFlows, f)))/(long)arrayGet(permanentSendedPacketsFlows, f)), 0.004511*(long)arrayGet(delayPacketsFlows, f)/((long)arrayGet(permanentSendedPacketsFlows, f))  ,(float) 1800000/(time/correctionFactors[f]/(long)arrayGet(permanentDeliveredPacketsFlows, f)));
//printf("flow %d	tx=%d	rx=%d	loss=%.2f	cf=%.2f	loss_cf=%.2f	|	delay=%.2f\n",f+1, (long)arrayGet(permanentSendedPacketsFlows, f), (int) arrayGet(permanentDeliveredPacketsFlows, f), (float)((long)arrayGet(permanentSendedPacketsFlows, f)- (int) arrayGet(permanentDeliveredPacketsFlows, f))/(long)arrayGet(permanentSendedPacketsFlows, f), 
//		correctionFactors[f],(float)((long)arrayGet(permanentSendedPacketsFlows, f)-(long) arrayGet(permanentDeliveredPacketsFlows, f))/(long)arrayGet(permanentSendedPacketsFlows, f),0.004511*(long)arrayGet(delayPacketsFlows, f)/((long)arrayGet(permanentSendedPacketsFlows, f))
//		);

//printf("%.2f	%.2f	%.2f\n", r->packetsLossFlows[f], 0.004511*r->delayFlows[f]  ,(float) 1800000/r->meanIntervalFlow[f]);

			//r->meanIntervalFlow[f] = (float) (time/correctionFactors[f]/(long)arrayGet(permanentDeliveredPacketsFlows, f));
	}
	/*
	FILE  *arq_result;
    char arq_name[25];
	sprintf(arq_name,"ns3/ScenarioGrid6_netResultExt");
    
	arq_result = fopen(arq_name, "a+");
	
	float lossPacket =0;
	for (int f = 0; f < numberOfFlows; f++) {
		
		lossPacket = 1-(correctionFactors[f]* (long) arrayGet(permanentDeliveredPacketsFlows, f) / (long)arrayGet(permanentSendedPacketsFlows, f));
		
		
		fprintf(arq_result,"%.2f	%.2f	%.2f\n", 100*lossPacket, 0.004511*(long)arrayGet(delayPacketsFlows, f)/((long)arrayGet(permanentDeliveredPacketsFlows, f))  ,(float) 1800000/r->meanIntervalFlow[f]);

		printf("%.2f	%.2f	%.2f\n", r->packetsLossFlows[f], 0.004511*r->delayFlows[f]  ,(float) 1800000/r->meanIntervalFlow[f]);

		
	
	
	}
   
    fclose(arq_result);
	*/
	/*
	 * Return the average interval.
	 */
		 
	r->meanInterval=meanInterval;

	arrayFree(permanentDeliveredPacketsFlows);
	free(permanentDeliveredPacketsFlows);
	arrayFree(permanentSendedPacketsFlows);
	free(permanentSendedPacketsFlows);
	arrayFree(delayFlows);
	free(delayFlows);
	arrayFree(idPacketFlows);
	free(idPacketFlows);	
	free(correctionFactors);
	arrayFree(deliveredPacketsFlows);
	free(deliveredPacketsFlows);
	free(blockedLinks);
	arrayFree(priorityBlockedLinks);
	free(priorityBlockedLinks);
	free(linkIndexBase);
	stateStorageFreeWithData(stateStorage);
	free(stateStorage);
	graphFree(conflict);
	free(conflict);
	queuesFree(queues);
	free(queues);
	listFree(waitingNodes);
	free(waitingNodes);
	listFreeWithData(onTransmissionPackets);
	free(onTransmissionPackets);

//printf("Leaving at %lu and returning %.2f\n", times(NULL), meanInterval);
//printf("We had %u packets at %llu and %u packets at %llu\n", stateGetDeliveredPackets(oldState), stateGetCurrentTime(oldState), stateGetDeliveredPackets(state), stateGetCurrentTime(state));

	
	 
	return(r);
}
		


