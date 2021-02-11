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

//		listDelLastWithData(queues->packets[node]);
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
	}

	conflict = graphNew(numberOfLinks);

	for (i = 0; i < arrayLength(paths); i++) {

		path1 = arrayGet(paths, i);
		for (j = 0; j < arrayLength(path1) - 1; j++) {

			head1 = (long) arrayGet(path1, j);
			tail1 = (long) arrayGet(path1, j+1);
			for (k = i; k < arrayLength(paths); k++) {

				path2 = arrayGet(paths, k);
				for (l = (k == i) ? j : 0; l < arrayLength(path2) - 1; l++) {

					head2 = (long) arrayGet(path2, l);
					tail2 = (long) arrayGet(path2, l+1);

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
			}
		}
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

t_return * simulationSimulate(t_graph * graph, t_array * paths,t_array * FlowTimes) {

	int * linkIndexBase;
	t_graph * conflict;
	t_array * path;
	t_list * neighbors, * nodeQueue;
	t_list * waitingNodes, * onTransmissionPackets;
	t_array * blockedLinks, * priorityBlockedLinks;
	t_packet * newPacket, * packet, * codedPacket;
	t_state * oldState, * state;
	t_stateStorage * stateStorage;
	t_array * deliveredPacketsFlows, * permanentDeliveredPacketsFlows,  * permanentSendedPacketsFlows;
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
	float alfa = 0.8;
	float * correctionFactors;
	float correctionFactor;
	double tmp;
	int maxFlowsPerNode = 0;
	t_array * flowsPerNode;
	int haveToSaveState;
	int numberOfStates = 0;
	t_return * r;

	numberOfFlows = arrayLength(paths);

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
//printf("%ld ", (long) arrayGet(arrayGet(paths, i), 0));
		correctionFactors[i] = 1;

		node = (long) arrayGet(arrayGet(paths, i), 0);
		arrayInc(flowsPerNode, node);
		if ((long) arrayGet(flowsPerNode, node) > maxFlowsPerNode) maxFlowsPerNode = (long) arrayGet(flowsPerNode, node);

		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {
//printf("%ld ", (long) arrayGet(arrayGet(paths, i), j));
			lastNode = (long) arrayGet(arrayGet(paths, i), j - 1);
			node = (long) arrayGet(arrayGet(paths, i), j);
			tmp = 1 - 100.0/graphGetCost(graph, lastNode, node);
			if (tmp > 0)
				correctionFactors[i] *= (1 - exp(4 * log(tmp)));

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
//graphPrint(conflict);
	/*
	 * Allocate queueing information.
	 */
	//queues = queuesNew(graphSize(graph), 2 * maxFlowsPerNode);
	queues = queuesNew(graphSize(graph), 2 * numberOfFlows);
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

		/*
		 * Is the necessary link blocked?
		 */
		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, i, 0))) {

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

			arrayInc(idPacketFlows, i); 
		
			MALLOC(newPacket, sizeof(t_packet));
			newPacket->id = arrayGet(idPacketFlows, i); 
			newPacket->initialTime = time;
			newPacket->currentHop = 0;
			newPacket->flow = i;
			queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
			if (queuesSize(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0)) == 1)
				listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), 0)) + 1));
			stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop));
//printf("Packet %d added onTransmissionPackets for flow %d\n", newPacket->id, newPacket->flow);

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
					 */
					
					MALLOC(newPacket, sizeof(t_packet));
					newPacket->initialTime = time;
					newPacket->currentHop = 0;
					newPacket->flow = packet->flow;
					queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					if (queuesSize(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0)) == 1)
						listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), 0)) + 1));
					
				
				}
#endif
				/*
				 * Has the packet arrived in its final
				 * destination?
				 */
				if (packet->currentHop == arrayLength(arrayGet(paths, packet->flow)) - 1) {

					/*
					 * Yes. Update the number of delivered packets and
					 * free the packet.
					 */
//printf("Packet just delivered for flow %d %d - %ld %ld %ld %ld\n", packet->flow, packet->id, time, packet->initialTime, time - packet->initialTime, (long) arrayGet(delayPacketsFlows,packet->flow) + (time - packet->initialTime));
					arrayInc(permanentDeliveredPacketsFlows, packet->flow);
					arrayInc(deliveredPacketsFlows, packet->flow);
					arraySet(permanentSendedPacketsFlows, packet->flow, packet->id);
					arraySet(delayFlows, packet->flow, (long)arrayGet(delayFlows,packet->flow) + (time - packet->initialTime)  );
					
//printf("Delay Packet delivered for flow %d - %ld\n", packet->flow, (long)arrayGet(delayFlows,packet->flow) + (time - packet->initialTime));
				
					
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
		 * Now we loop through the list of the waiting nodes
		 * to see if we can transmit their packets.
		 */
		lastNode = (long) listEnd(waitingNodes) - 1;

		for (node = (long) listBegin(waitingNodes); node; node = (long) listNext(waitingNodes)) {

			/*
			 * Node is stored as node + 1 to avoid NULL values.
			 */
			node--;
//printf("Node %d\n", node);
			/* 
			 * Always take the first packet of the node's buffer.
			 */
			packet = queuesFirst(queues, node);

			/*
			 * Is the necessary link blocked?
			 */
			if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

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
			 * is the link priority blocked?
			 */
			if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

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
			if (packet->currentHop == 0 && packet->flow == 0) haveToSaveState = 1;

			/*
			 * Update hop and ETA.
			 */

			packet->ETA = graphGetCost(graph,
					(long) arrayGet(path, packet->currentHop),
					(long) arrayGet(path, packet->currentHop + 1));
			packet->currentHop = -(packet->currentHop + 1);

			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
//printf("time %.2f: transmiting packet between %d and %d\n", time, (long) arrayGet(path, packet->currentHop), (long) arrayGet(path, packet->currentHop + 1));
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

				arrayInc(idPacketFlows, packet->flow); 
				
				MALLOC(newPacket, sizeof(t_packet));
				newPacket->id = arrayGet(idPacketFlows, packet->flow); 
				newPacket->initialTime = time;
				newPacket->currentHop = 0;
				newPacket->flow = packet->flow;
				queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
//printf("Packet %d added onTransmissionPackets for flow %d\n", newPacket->id, newPacket->flow);
				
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

			
			//stateSetLossPacketsFlows(state,packetLossFlows);
//if (time > 10000){
//printf(WEIGHT_FORMAT "(%d) ", time, deliveredPackets);		
//fflush(stdout);
//break ;
//}
//printf("At " WEIGHT_FORMAT ":", time);
//statePrint(state);
			oldState = stateLookupAndStore(state, stateStorage);

			if (oldState != NULL) {
//printf("Found perfect solution\n");
//statePrint(state);
//statePrint(oldState);
				correctionFactor = 0;
				for (i = 0; i < numberOfFlows; i++) {
//printf("permanentDeliveredPacketsFlows %d correctionFactors[%d] = %.2f\n", (long) arrayGet(permanentDeliveredPacketsFlows, i) , i, correctionFactors[i]);
					correctionFactor += correctionFactors[i] * (long) arrayGet(permanentDeliveredPacketsFlows, i);
				}
				if (deliveredPackets) {
//printf("deliveredPackets %d CorrectionFactor = %.2f\n", deliveredPackets, correctionFactor);
					correctionFactor /= deliveredPackets;
//printf("CorrectionFactor = %f\n", correctionFactor);
					double deliveredPacketsBetweenStates = (correctionFactor * ((float) (stateGetDeliveredPackets(state) - stateGetDeliveredPackets(oldState))));
//printf("deliveredPacketsBetweenStates = %f\n", deliveredPacketsBetweenStates);
					
					for (int f = 0; f < numberOfFlows; f++){ 
						double deliveredPacketsFlowsBetweenStates = (correctionFactors[f] * ((float) (arrayGet(stateGetDeliveredPacketsFlows(state),f) - arrayGet(stateGetDeliveredPacketsFlows(oldState),f))));
						long sendedPacketsFlowsBetweenStates = 	(long) (arrayGet(stateGetSendedPacketsFlows(state),f) - arrayGet(stateGetSendedPacketsFlows(oldState),f));
						
						double packetsLossFlows = 1- deliveredPacketsFlowsBetweenStates/sendedPacketsFlowsBetweenStates;
						
						
						//printf("lossPacketsFlowsBetweenStates = %d ,  deliveredPacketsFlowsBetweenStates = %f\n", lossPacketsFlowsBetweenStates, deliveredPacketsFlowsBetweenStates);
//if (deliveredPacketsFlowsBetweenStates<0) printf("deliveredPacketsFlowsBetweenStates = %f\n", deliveredPacketsFlowsBetweenStates);
					
						if (deliveredPacketsFlowsBetweenStates != 0){
							r->meanIntervalFlow[f] = ((float) (stateGetCurrentTime(state) - stateGetCurrentTime(oldState))) / deliveredPacketsFlowsBetweenStates;
							r->packetsLossFlows[f] = 100* packetsLossFlows;
							r->delayFlows[f]=(long) (arrayGet(stateGetDelayFlows(state),f) - arrayGet(stateGetDelayFlows(oldState),f))/deliveredPacketsFlowsBetweenStates;
							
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
//printf("meanInterval = %f\n", meanInterval);
//printf("meanIntervalState = %f\n",(float) (stateGetCurrentTime(state))/correctionFactor/(float) (stateGetDeliveredPackets(state)));


				}
				else{ 
					meanInterval = GRAPH_INFINITY;
					for (int f = 0; f < numberOfFlows; f++){ 
						r->meanIntervalFlow[f] = GRAPH_INFINITY;
						r->packetsLossFlows[f] = 100;
						r->delayFlows[f]=0;
					}
					
				}
				stateFree(state);
				free(state);
				break ;
			}
			else {

				numberOfStates++;
#define MAX_NUMBER_OF_STATES	1000
				if (numberOfStates >= MAX_NUMBER_OF_STATES) {
					//printf("-----LIMIT\n");
					meanInterval = (float) time / (float) deliveredPackets;
					
					
					for (int f = 0; f < numberOfFlows; f++){ 
						r->meanIntervalFlow[f] = (float) time / (long) arrayGet(permanentDeliveredPacketsFlows,f) ;
						r->packetsLossFlows[f] = 100*(1- correctionFactors[f]*(long) arrayGet(permanentDeliveredPacketsFlows,f)/(long) arrayGet(permanentSendedPacketsFlows,f));
						r->delayFlows[f]=(long) arrayGet(delayFlows,f)/ (long) arrayGet(permanentDeliveredPacketsFlows,f);
					}
					
					
					break ;

				}
			}
		}
		else {

			stateFree(state);
			free(state);
		}

		/*
		 * Check if our time constraint has been reached.
		 */
		
		for (i = 0; i < numberOfFlows; i++) {

			if ((unsigned long) arrayGet(deliveredPacketsFlows, i) < 1) break ;
		}

		if (i == numberOfFlows) {

			
			for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);
			
			
//printf("Closing cicle %d at time %d with %d delivered packets\n", lookAhead, time, deliveredPackets);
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

			if (lookAhead > 3) {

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
		   
		    
			//r->meanIntervalFlow[f] = (float) (time/correctionFactors[f]/(long)arrayGet(permanentDeliveredPacketsFlows, f));
			
			
//printf("meanIntervalFlow[%d] = %f\n", f, r->meanIntervalFlow[f]);
			
			
	}
	
	FILE  *arq_result;
    char arq_name[25];
	//sprintf(arq_name,"ns3/ScenarioGrid6_netResult");
    
   
    float lossPacket =0;
	//arq_result = fopen(arq_name, "a+");
	for (int f = 0; f < numberOfFlows; f++) {
		
		//lossPacket = 1-(correctionFactors[f]* (long) arrayGet(permanentDeliveredPacketsFlows, f) / (long)arrayGet(permanentSendedPacketsFlows, f));
		
		//printf("permanentDeliveredPacketsFlows: %d | stateDeliveryPacketsFlows: %d \n",(long) arrayGet(permanentDeliveredPacketsFlows, f),  (long) arrayGet(stateGetDeliveredPackets(state), f)-(long) arrayGet(stateGetDeliveredPackets(oldState), f)); 
		
		//printf("flow %d - permanentDeliveredPacketsFlows: %d | stateDeliveryPacketsFlows: %ld \n",f,(long) arrayGet(permanentDeliveredPacketsFlows, f), (long)stateGetDeliveredPackets(oldState));//,  (long) arrayGet(stateGetDeliveredPackets(state), f)-(long) arrayGet(stateGetDeliveredPackets(oldState), f)); 
		//printf("%.2f	%.2f	%.2f\n", r->packetsLossFlows[f], 0.004511*r->delayFlows[f]  ,(float) 1800000/r->meanIntervalFlow[f]);

		//fprintf(arq_result,"%.2f	%.2f	%.2f\n", 100*lossPacket, 0.004511*(long)arrayGet(delayPacketsFlows, f)/((long)arrayGet(permanentDeliveredPacketsFlows, f))  ,(float) 1800000/r->meanIntervalFlow[f]);

		
	}
	
	
   
    //fclose(arq_result);
	
	/*
	 * Return the average interval.
	 */
	 
	 
	//printf("cost %f", 	meanInterval); 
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
	arrayFree(blockedLinks);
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

	/*
	 * Return the average interval.
	 */
	
	 
	return(r);
}
		


