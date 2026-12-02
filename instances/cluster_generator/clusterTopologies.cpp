#include <cstdio>
#include <iostream>
#include <cmath>
#include <queue>
#include <limits>
#include <cstdio>

#include "topologies.hpp"

/* Topology building functions */

// compute the number of hops required from node A to node B for mesh and torus2D
void computeHopsTorus(topology_t *clusterTopology){

    unsigned int N = clusterTopology->N;
    unsigned int **interconnect = clusterTopology->interconnect;
    unsigned int **adjacency = (unsigned int**)malloc(clusterTopology->N * sizeof(unsigned int *));
    for(unsigned int n = 0; n<N; n++){

        adjacency[n] = (unsigned int*)malloc(clusterTopology->N * sizeof(unsigned int));
        
        for(unsigned int s = 0; s<N; s++){
        
            adjacency[n][s] = interconnect[n][s];
        }
    }

    unsigned int n = sqrt(N); // nodes on each row of the mesh

    // set first level latencies
    for(unsigned int node = 0; node < N; node++){

        for(unsigned int goal = 0; goal<N; goal++){

            if(node == goal){

                continue;
            }

            // if directly connected, set latency
            if(interconnect[node][goal]){
                
                continue;
            }

            // BFS

            // initialize queue to store nodes
            std::queue<unsigned int> queue;

            // number of hops from source to goal
            unsigned int *distance = (unsigned int*)calloc(N, sizeof(unsigned int));

            // Whether each node has already been visited
            unsigned int *explored = (unsigned int*)calloc(N, sizeof(unsigned int));

            for(unsigned int i = 0; i < N; i++){
                explored[i] = 0;
            }

            // current node
            queue.push(node);
            explored[node] = 1;
            distance[node] = 0;

            // final number of hops
            unsigned int hops = 0;

            
            while(!queue.empty()){

                // get first element in the queue
                unsigned int v = queue.front();
                queue.pop();

                // goal found (the first that finds it will be the shortest path)
                if(v == goal){

                    hops = distance[goal];
                    break;
                }

                // loop over nodes connected to v
                for(unsigned int i = 0; i<N; i++){

                    if(adjacency[v][i] && !explored[i]){

                        explored[i] = 1;
                        distance[i] = distance[v] + 1;
                        queue.push(i);
                    }
                }
            }

            free(explored);
            free(distance);

            interconnect[node][goal] = hops;
        }
    }
}

// compute bandwidth for mesh and torus2D
void computeBandwidthTorus(topology_t *clusterTopology){

    unsigned int N = clusterTopology->N;
    unsigned int **bandwidthMatrix = clusterTopology->bandwidthMatrix;

    // set first level latencies
    for(unsigned int i = 0; i < N; i++){

        for(unsigned int j = 0; j<N; j++){

            if(i!=j){
                bandwidthMatrix[i][j] = clusterTopology->linkBand;
            }
        }
    }
}

void computeLatenciesTorus(topology_t *clusterTopology){

    unsigned int N = clusterTopology->N;
    unsigned int **interconnect = clusterTopology->interconnect;
    unsigned int **latencies = clusterTopology->latencies;


    // set first level latencies
    for(unsigned int i = 0; i < N; i++){

        for(unsigned int j = 0; j<N; j++){

            latencies[i][j] = 
                clusterTopology->hopLatency * interconnect[i][j] + 
                clusterTopology->nodeHopLatencyPCIe[i] + clusterTopology->nodeHopLatencyPCIe[j];
        }
    }
}

void buildTorus(topology_t *clusterTopology) {

    // get cluster structure info
    unsigned int N = clusterTopology->N;
    unsigned int **interconnect = clusterTopology->interconnect;
    unsigned int dimensions = clusterTopology->d;
    unsigned int *dimensionSizes = clusterTopology->dimensionSizes;

    // calculate strides for each dimension
    unsigned int *strides = (unsigned int*)malloc(dimensions * sizeof(unsigned int));
    unsigned int stride = 1;
    for(unsigned int d = 0; d < dimensions; d++) {

        strides[d] = stride;
        stride *= dimensionSizes[d];
    }

    // initialize adjacency matrix
    for(unsigned int i = 0; i < N; i++) 
        for(unsigned int j = 0; j < N; j++) 
            interconnect[i][j] = 0;

    // construct the torus connections looping over nodes
    for(unsigned int node = 0; node < N; node++) {

        // loop over dimensions to set the neighboors of the node on each dimension
        for(unsigned int d = 0; d < dimensions; d++) {

            // number of elements in the dimension
            unsigned int L = dimensionSizes[d];

            // the stride to move to the next dimension
            unsigned int s = strides[d];

            // doordinate of the node in dimension d
            unsigned int coordinate = (node / s) % L;

            /* connect to neighboors */
            // positive neighbor
            unsigned int positiveNeighbor;
            if(coordinate == L - 1) 
                positiveNeighbor = node - (L - 1) * s;
            else
                positiveNeighbor = node + s;

            // negative neighbor
            unsigned int negativeNeighbor;
            if(coordinate == 0) 
                negativeNeighbor = node + (L - 1) * s;
            else 
                negativeNeighbor = node - s;

            // avoid self-connections (dimensions of size 1)
            if(positiveNeighbor != node) {

                interconnect[node][positiveNeighbor] = 1;
                interconnect[positiveNeighbor][node] = 1;
            }

            if(negativeNeighbor != node) {

                interconnect[node][negativeNeighbor] = 1;
                interconnect[negativeNeighbor][node] = 1;
            }
        }
    }

    free(strides);

    // compute number of hops, bandwidths and latencies
    computeHopsTorus(clusterTopology);
    computeBandwidthTorus(clusterTopology);
    computeLatenciesTorus(clusterTopology);

    // Compute topology scores
    for(unsigned int i = 0; i < N; i++) {

        for(unsigned int j = 0; j < N; j++) {

            clusterTopology->clusterTopoScore[i][j] = 2 + interconnect[i][j];
        }
    }
}



void buildFatTree(topology_t *clusterTopology){

    unsigned int i,j;
    
    // topological properties
    unsigned int N = clusterTopology->N; // number of nodes --> computed from the other two
    unsigned int k = clusterTopology->k; // number of ports
    unsigned int l = clusterTopology->l; // hierarchy

    // compute N
    clusterTopology->N = pow(k,l); //2 * pow((k / 2), l);
    N = clusterTopology->N; 

    // each group has k nodes, so 2 groups have k*k nodes

    // resulting network
    unsigned int **interconnect = clusterTopology->interconnect;
    unsigned int **latencies = clusterTopology->latencies;
    unsigned int **bandwidthMatrix = clusterTopology->bandwidthMatrix;
    unsigned int linkBand = clusterTopology->linkBand;
    unsigned int **clusterTopoScore = clusterTopology->clusterTopoScore;


    // loop over levels and compute the number of hops on each level of the hierarchy
    for(unsigned int level = 1; level <= l; level++){

        unsigned int groupSize = pow(k, level);
        for(i = 0; i < N; i++){

            unsigned int groupIndex = i / groupSize;

            for(j = groupIndex * groupSize; j < groupIndex * groupSize + groupSize; j ++){

                // if not 0 already set
                if(i != j && interconnect[i][j] == 0){
                    
                    interconnect[i][j] = level * 2;
                }
            }
        }
    }

    // set latencies, throughputs and topological scores
    for(unsigned int i = 0; i<N; i++){
        
        for(unsigned int j = 0; j<N; j++){

            if(i!=j){

                bandwidthMatrix[i][j] = linkBand;
                
                // go through the PCIe links and then the interconnect. Add latency
                latencies[i][j] = 
                    clusterTopology->hopLatency * interconnect[i][j] + clusterTopology->nodeHopLatencyPCIe[i] + clusterTopology->nodeHopLatencyPCIe[j];

                clusterTopoScore[i][j] = 3 + interconnect[i][j];
            }
        }
    }
}

void buildDragonfly(topology_t *clusterTopology){


}



void buildTopology(topology_t *clusterTopology){

    // select the topology to build
    switch(clusterTopology->topo){
        case MESH:
            printf(" > Mesh topology deprecated\n");
            //buildMesh(clusterTopology);
            break;
        case TORUS:
            buildTorus(clusterTopology);
            break;
        case FATTREE:
            buildFatTree(clusterTopology);
            break;
        case DRAGONFLY:
            printf(" > Dragonfly topology not implemented\n");
            //buildDragonfly(clusterTopology);
            break;
    }
}



void printTorus(topology_t *clusterTopology, unsigned int **matrix){

    unsigned int N = clusterTopology->N;

    unsigned int n = sqrt(N);

    for(unsigned int node = 0; node<N; node++){

        printf("-- Printing node %u\n==============\n", node);
        for(unsigned int i = 0; i<n; i++){

            for(unsigned int j = 0; j<n; j++){

                printf("%u ", matrix[node][i * n + j]);
            }
            printf("\n");
        }
        printf("\n");
    }
}


void printFatTree(topology_t *clusterTopology, unsigned int **matrix){

    unsigned int N = clusterTopology->N;
    for(unsigned int i = 0; i<N; i++){

        printf("-- Printing node %u\n==============\n", i);

        for(unsigned int j = 0; j<N; j++){

            printf("%u ", matrix[i][j]);
        }
        printf("\n");
    }
    printf("\n");
    
    return;
}

void printDragonfly(topology_t *clusterTopology, unsigned int **matrix){
    return;
}

void printTopology(topology_t *clusterTopology, unsigned int **matrix){

    switch(clusterTopology->topo){
        case MESH:
            printf(" > Mesh topology deprecated\n");
            break;
        case TORUS:
            printTorus(clusterTopology, matrix); // mesh and torus2D are printed equally
            break;
        case FATTREE:
            printFatTree(clusterTopology, matrix);
            break;
        case DRAGONFLY:
            printf(" > Dragonfly topology not implemented\n");
            //printDragonfly(clusterTopology, matrix);
            break;
    }
}


