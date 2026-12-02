#include "libMGSP.hpp"
#include "jobQueue.hpp"

#include <vector>
#include <algorithm>
#include <math.h>

using namespace std;

/* Initialize cluster topology score */

void printAllocGPUs(allocation_t *alloc){

    for(unsigned int g = 0; g < alloc->nGPUs; g++){

        printf("%zu ", alloc->gpus[g]);
    }
    printf("\n");
}


/* 
    Register resources allocations and deallocations 
*/

// register resource allocation in cluster state
void allocateResources(allocation_t *alloc, cluster_t *cluster){

    unsigned int nAllocated = 0;

    // loop over GPUs in the allocation
    for(unsigned int i = 0; i<alloc->nGPUs; i++){

        // in reconfiguration, it is possible to reallocate an already allocated resource, 
        // then, use the counter to check for real allocation
        if(cluster->avGPUs[alloc->gpus[i]]){
        
            nAllocated ++;
            cluster->avGPUs[alloc->gpus[i]] = 0; // GPU is not available
            cluster->nAvPerNode[cluster->nodeOfGPU[alloc->gpus[i]]] ++;
        }
    }

    cluster->nAv -= nAllocated;

    printf(" >> Allocating resources: ");
    printAllocGPUs(alloc);
    printf(" >> Av. GPUs = %zu\n", cluster->nAv);
}

// register resource deallocation in cluster state
void deallocateResources(allocation_t *alloc, cluster_t *cluster){

    // loop over GPUs in the allocation
    for(unsigned int i = 0; i<alloc->nGPUs; i++){

        cluster->avGPUs[alloc->gpus[i]] = 1; // GPU is again available

        cluster->nAvPerNode[cluster->nodeOfGPU[alloc->gpus[i]]] --;
    }

    cluster->nAv += alloc->nGPUs;

    printf(" >> Deallocating resources: ");
    printAllocGPUs(alloc);
    printf(" >> Av. GPUs = %zu\n", cluster->nAv);
}

void initializeNodesArray(allocation_t *alloc, cluster_t *cluster){

    // initialize the nodes of the 
    vector<unsigned int> nodes;

    // get first GPU node
    unsigned int prevNode = cluster->nodeOfGPU[alloc->gpus[0]];
    nodes.push_back(prevNode);

    // get nodes in alloc
    for(unsigned int gpu = 1; gpu < alloc->nGPUs; gpu++){

        unsigned int node = cluster->nodeOfGPU[alloc->gpus[gpu]];
        if(node != prevNode){

            nodes.push_back(node);
            prevNode = node;
        }
    }

    // move to cluster sturcture
    alloc->nNodes = nodes.size();
    alloc->nodes = (unsigned int*)calloc(alloc->nNodes, sizeof(unsigned int));
    for(unsigned int node = 0; node < nodes.size(); node++){

        alloc->nodes[node] = nodes[node];
    }
}

/*
    Locality-score related functions
*/

unsigned int computeOptTopoScoreTorus(unsigned int nNodes, cluster_t *cluster){

    clusterTopology_t *clusterTopo = &cluster->clusterTopology;

    // update the number of nodes to consider
    while(nNodes <= cluster->N){

        printf(" >> nNodes = %zu / %zu: ", nNodes, cluster->N);

        // if the number of requested nodes is larger than the halve on each
        // dimension, then take the entire cluster as the max distance is the same
        /*if(nNodes > pow((cluster->clusterTopology.n / 2), cluster->clusterTopology.dim) + 1){
            nNodes = cluster->N;
        }*/

        // get factorizations
        vector<vector<unsigned int>> fAllocs = getAllocationsTorus(nNodes, clusterTopo->dim, clusterTopo->n);

        unsigned int minDist = 999999; // opt

        if(fAllocs.size()){
        
            for(auto falloc : fAllocs){

                printf("\n falloc = ");
                for(unsigned int i = 0; i<clusterTopo->dim; i++){
                    printf("%zu ", falloc[i]);
                }
                printf("\n");

                // compute distance
                unsigned int d = 0;
                for(unsigned int h = 0; h < clusterTopo->dim; h++)
                    if(falloc[h]>1)
                        d += min(falloc[h], (unsigned int)(clusterTopo->n / 2));

                if(d < minDist)
                    minDist = d;
            }
            printf(" %zu\n", minDist + 2);

            return minDist + 2;
        }
        nNodes ++;
    }

    // impossible case
    return 0;
}

unsigned int computeOptTopoScoreFatTree(unsigned int nNodes, cluster_t *cluster){

    clusterTopology_t *clusterTopo = &cluster->clusterTopology;

    unsigned int k = clusterTopo->k;
    unsigned int l = clusterTopo->l;

    unsigned int groupSize = 1;
    unsigned int levels = 1;

    // compute number of groups required
    while(groupSize < nNodes){
        groupSize *= k;
        levels ++;
    }

    // levels hierarchy levels are required for the allocation, so the optimal distance depends on the distance between the groups
    unsigned int node1 = 0;
    unsigned int node2 = groupSize - 1;

    // the distance between both nodes is the optimal
    return cluster->interTopoScore[node1 * cluster->N + node2]; //+ 2;
}


allocation_t* computeOptTopoScoreHomogeneous(unsigned int nGPUs, cluster_t *cluster){

    allocation_t *alloc = (allocation_t*)calloc(1,sizeof(allocation_t));

    // number of GPUs per node
    unsigned int nGPUsNode = cluster->nGPUsPerNode[0];

    // compute the optimal number of nodes
    alloc->nOptNodes = nGPUs / nGPUsNode;
    if(nGPUs % nGPUsNode != 0)
        alloc->nOptNodes ++;

    // if nGPUs <= nGPUsPerNode, then the optimal allocation is within the same node
    if(nGPUs <= nGPUsNode){

        // optimal distance depends on the intra-node topology
        switch(cluster->nodeTopo[0]){

            // for no hierarchical intra-node topologies, 
            // all intra-node allocations are optimal
            case PCIE_4: {

                alloc->optDist = 2;
                break;
            }
            case NVLINK_4: {
                alloc->optDist = 1;
                break;
            }
            case NVLINK_8: {
                alloc->optDist = 1;
                break;
            }
            // hierarchical intra-node topologies
            // combines NVLink and PCIe
            case HYBRID_4: {

                if(nGPUs > 2)
                    alloc->optDist = 2;
                else
                    alloc->optDist = 1;
                break;
            }
            case PCIE_8: {

                // two groups of four
                if(nGPUs > 4)
                    alloc->optDist = 3;
                else if (nGPUs > 2)
                    alloc->optDist = 2;
                break;
            }
            case HYBRID_8: {

                // two groups of four
                if(nGPUs > 4)
                    alloc->optDist = 3;
                else if(nGPUs > 2)
                    alloc->optDist = 2;
                else
                    alloc->optDist = 1;
            }
        }
    }
    else{

        switch(cluster->clusterTopology.enumTopology){

            case MESH:{

                break;
            }
            case TORUS:{

                // find the minimum distance to allocate noptNodes
                alloc->optDist = computeOptTopoScoreTorus(alloc->nOptNodes, cluster);
                break;
            }
            case FATTREE:{

                // find minimum distance to allocate nodes in a fat tree
                alloc->optDist = computeOptTopoScoreFatTree(alloc->nOptNodes, cluster);
                break;
            }
        }
    }
    return alloc;
}

// compute locality score of an allocation
void computeTopoScore(allocation_t *alloc, cluster_t *cluster, unsigned int optDist, unsigned int optNodes){

    unsigned int n = alloc->nGPUs;
    unsigned int maxDist = 1; // assume perfect score

    // locality score is the maximum pairwise locality score
    for(unsigned int gpu1 = 0; gpu1 < n; gpu1 ++){

        for(unsigned int gpu2 = 0; gpu2 < n; gpu2 ++){

            if(gpu1 != gpu2){

                unsigned int globalGPU1 = alloc->gpus[gpu1];
                unsigned int globalGPU2 = alloc->gpus[gpu2];

                // check nodes
                //printf(" Global GPUs 1 and 2, %zu %zu, node 1 = %zu node 2 = %zu\n", 
                //        globalGPU1, globalGPU2, cluster->nodeOfGPU[globalGPU1], cluster->nodeOfGPU[globalGPU2]);
                //fflush(stdout);
                unsigned int node1 = cluster->nodeOfGPU[globalGPU1];
                unsigned int node2 = cluster->nodeOfGPU[globalGPU2];

                // both GPUs in the same node
                if(node1 == node2){

                    unsigned int localGPU1 = globalGPU1 % cluster->nGPUsPerNode[node1];
                    unsigned int localGPU2 = globalGPU2 % cluster->nGPUsPerNode[node1];
                    unsigned int dist = cluster->intraTopoScore[node1][localGPU1 * cluster->nGPUsPerNode[node1] + localGPU2];
                    if(dist > maxDist)
                        maxDist = dist;
                }
                // GPUs in different nodes
                else{

                    unsigned int dist = cluster->interTopoScore[node1 * cluster->N + node2];

                    //printf(" Distance between %zu and %zu nodes = %zu\n", node1, node2, dist);
                    if(dist > maxDist)
                        maxDist = dist;
                }
            }
        }
    }

    printf(" -- opt dist = %zu, max dist = %zu\n", optDist, maxDist);
    fflush(stdout); 
    // compute topo score
    alloc->topoScore = (float)optDist / (float)maxDist;// * (float)alloc->nNodes / (float)alloc->nOptNodes;
}


/*
    Check allocation optimality on homogeneous cluster
*/

bool checkAllocOptimalityHomogeneous(allocation_t *alloc, cluster_t *cluster){

    return alloc->topoScore == 1.0;
}




allocation_t *tryAllocationInSubSet(cluster_t *cluster, unsigned int fGlobalGPU, unsigned int groupSize, unsigned int req){
    
    allocation_t *alloc = (allocation_t*)calloc(1, sizeof(allocation_t));
    alloc->nGPUs = req;
    alloc->gpus = (unsigned int*)calloc(req, sizeof(unsigned int));
    
    unsigned int nAlloc = 0;
    unsigned int globalGPU = fGlobalGPU;

    while(nAlloc < req && globalGPU - fGlobalGPU < groupSize){

        if(cluster->avGPUs[globalGPU]){
            
            alloc->gpus[nAlloc] = globalGPU;
            nAlloc++;
        }
        globalGPU ++;
    }

    // no enough resources available, return NULL
    if(nAlloc < req){
        
        free(alloc->gpus);
        free(alloc);
        return nullptr;
    }

    return alloc;
}


allocation_t *findBestAllocInNode(cluster_t *cluster, unsigned int node, unsigned int req){

    allocation_t *alloc = nullptr;

    // check if in node allocation is possible
    if(cluster->nAvPerNode[node] < req)
        return nullptr;

    // get node topology info
    enumIntraTopologies nodeTopo = cluster->nodeTopo[node];

    switch(nodeTopo){

        // PCIE_4, NVLINK_4 and NVLINK_8 are exactly equals
        case PCIE_4: {}
        case NVLINK_4: {}
        case NVLINK_8: {

            unsigned int fGlobalGPU = cluster->firstGPUPerNode[node];
            alloc = tryAllocationInSubSet(cluster, fGlobalGPU, cluster->nGPUsPerNode[node], req);
        }
        case HYBRID_4: {

            // if 2 GPUs, try to allocate a NVLink group
            bool found = false;
            if(req <= 2){

                unsigned int groupSize = 2;
                for(unsigned int group = 0; group<groupSize; group++){

                    if(!found){
                        
                        unsigned int fGlobalGPU = cluster->firstGPUPerNode[node] + group * groupSize;
                        alloc = tryAllocationInSubSet(cluster, fGlobalGPU, groupSize, req);

                        if(alloc)
                            found = true;
                    }
                }
            }

            // if no optimum allocation found, allocate
            if(!found){

                unsigned int fGlobalGPU = cluster->firstGPUPerNode[node];
                alloc = tryAllocationInSubSet(cluster, fGlobalGPU, cluster->nGPUsPerNode[node], req);
            }
            break;
        }
        case PCIE_8: {

            // two groups of 4 GPUs
            bool found = false;
            if(req <= 4){

                unsigned int nGroups = 2;
                unsigned int groupSize = 4;
                unsigned int nAllocated = 0, gpu = 0;
                unsigned int fGlobalGPU = cluster->firstGPUPerNode[node];

                for(unsigned int group = 0; group < nGroups; group++){
                    
                    if(!found){
                        
                        unsigned int fGlobalGPU = cluster->firstGPUPerNode[node] + group * groupSize;
                        alloc = tryAllocationInSubSet(cluster, fGlobalGPU, groupSize, req);

                        if(alloc)
                            found = true;
                    }
                }
            }

            if(!found){
                
                unsigned int fGlobalGPU = cluster->firstGPUPerNode[node];
                alloc = tryAllocationInSubSet(cluster, fGlobalGPU, cluster->nGPUsPerNode[node], req);
            }

            break;
        }
        case HYBRID_8: {

            bool found = false;

            if(req <= 2){

                unsigned int groupSize = 2;
                unsigned int nGroups = 4;
                
                for(unsigned int group = 0; group<nGroups; group++){

                    if(!found){
                    
                        unsigned int fGlobalGPU = cluster->firstGPUPerNode[node] + group * groupSize;
                        alloc = tryAllocationInSubSet(cluster, fGlobalGPU, groupSize, req);

                        if(alloc)
                            found = true;
                    }
                }
            }
            if(!found && req <= 4){
                
                unsigned int groupSize = 4;
                unsigned int nGroups = 2;
                
                for(unsigned int group = 0; group<nGroups; group++){

                    if(!found){
                    
                        unsigned int fGlobalGPU = cluster->firstGPUPerNode[node] + group * groupSize;
                        alloc = tryAllocationInSubSet(cluster, fGlobalGPU, groupSize, req);

                        if(alloc)
                            found = true;
                    }
                }
            }
            if(!found){

                unsigned int groupSize = 8;
                unsigned int fGlobalGPU = cluster->firstGPUPerNode[node];
                alloc = tryAllocationInSubSet(cluster, fGlobalGPU, groupSize, req);
            }
            break;
        }
    }

    return alloc;
}


allocation_t* findResourcesSequential(unsigned int n, cluster_t *cluster){

    // allocate resources for allocation
    allocation_t *alloc = (allocation_t*)calloc(1, sizeof(allocation_t));
    alloc->nGPUs = n;
    alloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));

    // loop over GPUs in the cluster and find the available ones
    unsigned int nAllocated = 0, gpu = 0;
    while(nAllocated < n && gpu < cluster->nGPUs){

        // add GPU to allocation if available
        if(cluster->avGPUs[gpu]){

            alloc->gpus[nAllocated] = gpu;
            nAllocated ++;
        }

        gpu++;
    }

    // no enough resources available, return NULL
    if(nAllocated < n){
        free(alloc->gpus);
        free(alloc);
        return nullptr;
    }

    printAllocGPUs(alloc);

    // compute locality score
    allocation_t *optAllocProps = computeOptTopoScoreHomogeneous(n, cluster);
    computeTopoScore(alloc,cluster, optAllocProps->optDist, optAllocProps->nOptNodes);
    free(optAllocProps);

    return alloc;
}


allocation_t* reconfigureResourcesSequential(job_t *job, allocation_t *prevAlloc, unsigned int n, cluster_t *cluster){

    // new resource allocation
    allocation_t *alloc = (allocation_t*)calloc(1, sizeof(allocation_t));
    alloc->nGPUs = n;
    alloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));


    unsigned int nAllocated = prevAlloc->nGPUs; // allocated from previous allocation
    unsigned int prevGPUIndex = 0;
    unsigned int gpuIndex = 0;

    // loop over GPUs in the cluster and find the available ones

    if(n > prevAlloc->nGPUs){
    
        for(unsigned int g = 0; g<prevAlloc->nGPUs; g++){

            alloc->gpus[g] = prevAlloc->gpus[g];
        }

        while(nAllocated < n && gpuIndex < cluster->nGPUs){

            // add GPU to allocation if available
            if(cluster->avGPUs[gpuIndex]){

                alloc->gpus[nAllocated] = gpuIndex;
                nAllocated ++;
            }

            gpuIndex++;
        }
    }
    else if(n < prevAlloc->nGPUs){
        
        for(unsigned int i = 0; i < n; i ++){
            
            alloc->gpus[i] = prevAlloc->gpus[i];  
            nAllocated ++;
        }
    }

    // no enough resources available, return NULL
    if(nAllocated < n){
        free(alloc->gpus);
        free(alloc);
        return nullptr;
    }

    //computeTopoScore(alloc,cluster);

    return alloc;
}




/* 
    Torus related allocation functions 
*/

// generate all possible factorizations recursively
void generateAllocations(unsigned int rN, unsigned int rD, unsigned int n, vector<unsigned int>& current, vector<vector<unsigned int>>& allocations){
    
    if (rD == 0 || rN == 0)
        return;

    // if it is the last dimension to fill, its only possible value is the number of remaining nodes
    if (rD == 1){
        
        current.push_back(rN); // add the number of nodes in the dimension to the allocation
        allocations.push_back(current); // add a current copy to the vector of allocations
        current.pop_back(); // restore current
        return;
    }

    // fill recursively remaining dimensions
    for (unsigned int i = 1; i <= min(rN,n); ++i) {
    
        // i is a valid number of nodes in the dimension if rN % i == 0
        if (rN % i == 0) {

            current.push_back(i); // add i to the current allocation
            generateAllocations(rN / i, rD - 1, n, current, allocations); // fill allocation recursively
            current.pop_back(); // restore current to keep finding allocations
        }
    }
}

// generate all permutations of an allocation
void generatePermutations(vector<unsigned int>& allocation, unsigned int index, vector<vector<unsigned int>>& results){
    
    if (index == allocation.size()) {
        results.push_back(allocation);
        return;
    }

    // generate all possible permutations of the given allocation
    for (unsigned int i = index; i < allocation.size(); ++i) {
        swap(allocation[index], allocation[i]);
        generatePermutations(allocation, index + 1, results);
        swap(allocation[index], allocation[i]);
    }
}

// generate all allocations with N nodes for D dimensional Torus
vector<vector<unsigned int>> getAllocationsTorus(unsigned int N, unsigned int D, unsigned int n){
    
    vector<vector<unsigned int>> factorizations;
    vector<vector<unsigned int>> allocations;
    vector<unsigned int> current; // helper to build allocations

    // generate all D dimensional factorizations to get N
    //generateAllocations(N, D, current, factorizations);
    generateAllocations(N, D, n, current, factorizations);

    // loop over allocations and generate permutations - all possible allocations
    /*for (auto allocation : factorizations) {
         
        generatePermutations(allocation, 0, allocations);
    }*/
    
    // check if the proposed allocation is feasible
    for(vector<unsigned int> falloc: factorizations){
        
        bool valid = true;
        for(unsigned int h = 0; h<D; h++){
            
            if(falloc[h] > n){
                valid = false;
            }
        }
        
        if(valid){

            allocations.push_back(falloc);
        }
    }

    return allocations;
}


allocation_t *tryTorusAllocationHomogeneous(unsigned int ngpus, unsigned int n, unsigned int D, unsigned int bn, vector<unsigned int> falloc, cluster_t *cluster){

    allocation_t *alloc = nullptr;

    // get cluster topology information
    clusterTopology_t *clusterTopology = &cluster->clusterTopology;

    // helper variable to loop over N dimensions
    vector<unsigned int> v;
    for(unsigned int d = 0; d<D; d++)
        v.push_back(0);


    // selected nodes and gpus for allocation
    vector<unsigned int> nodes;
    vector<unsigned int> gpus;

    // compute the total number of nodes to evaluate
    unsigned int nEvals = 1;
    for(unsigned int d = 0; d<D; d++){
        nEvals *= falloc[d];
    }

    // try to allocate
    unsigned int i = 0;
    while(i < nEvals && gpus.size() < ngpus){

        // node index
        unsigned int index = 0;

        // loop over dimensions and compute the index to the iteration i
        for(unsigned int d = 0; d<D; d++){

            // calculate the position of bn in the current
            // dimension, and compute whether it moves to the other
            // extreme of the torus
            unsigned int pos = (bn / (unsigned int)pow(n, D - 1 - d)) % n;

            // position of the node in the dimension
            unsigned int cV = (v[D - 1 - d] + pos) % n;

            // calculate index
            index += pow(n, D- 1 - d) * cV; 
        }

        // add node and node GPUs to the allocation
        if(cluster->nAvPerNode[index]){
            
            // add node
            nodes.push_back(index);

            // loopo over node GPUs and add to allocation
            for(unsigned int gpu = 0; gpu<cluster->nGPUsPerNode[index]; gpu++){

                if(cluster->avGPUs[cluster->firstGPUPerNode[index] + gpu]){
                    gpus.push_back(cluster->firstGPUPerNode[index] + gpu);
                }
            }
        }

        // update next node index
        unsigned int u = D - 1;
        bool finished = false;
        while(!finished){

            finished = true;
            v[u] ++;
            if(v[u] == falloc[u]){
                
                finished = false;
                for(unsigned int ud = u; ud<D; ud++)
                    v[ud] = 0;

                if(u == 0)
                    finished = true;
                u--;
            }
        }

        i++;
    }

    // check if allocation is valid
    //printf(" - Found GPUs : %zu (%zu required)\n", gpus.size(), ngpus);
    if(gpus.size() >= ngpus){

        alloc = (allocation_t*)calloc(1,sizeof(allocation_t));
        alloc->nGPUs = ngpus;
        alloc->gpus = (unsigned int*)calloc(ngpus, sizeof(unsigned int));
        for(unsigned int g = 0; g < ngpus; g++){

            alloc->gpus[g] = gpus[g];
        }
    }

    return alloc;
}


allocation_t* findResourcesTopoTorus(unsigned int n, unsigned int nNodes, cluster_t *cluster, allocation_t *optAllocProps){

    // allocation to return
    allocation_t *alloc = nullptr;
    clusterTopology_t *clusterTopology = &cluster->clusterTopology;
    unsigned int D = clusterTopology->dim;
    
    // loop until a feasible allocation is found 
    unsigned int eNodes = nNodes; // try to allocate the minimum number of nodes

    // loop until a feasible allocation is found. Increase the number of nodes until all nodes are used
    while(eNodes <= cluster->N){

        // if the number of requested nodes is larger than the halve on each
        // dimension, then take the entire cluster as the max distance is the same
        //if(eNodes > pow((clusterTopology->n / 2), D) + 1)
        //    eNodes = cluster->N;


        // get the possible geometrical allocations for eNodes
        vector<vector<unsigned int>> fAllocs = getAllocationsTorus(eNodes, D, clusterTopology->n);

        // loop over nodes, where the node is where the allocation starts
        unsigned int bn = 0;

        // loop until a feasible allocation is found or all possible
        // allocations are evaluated
        while(bn < cluster->N){

            // loop over possible allocations until an available one is found
            for (auto falloc : fAllocs) {

                allocation_t *tmpAlloc = tryTorusAllocationHomogeneous(n, clusterTopology->n, D, bn, falloc, cluster);
                
                if(tmpAlloc){
                    
                    printAllocGPUs(tmpAlloc);

                    // compute topology score and check if it is better than the previous
                    computeTopoScore(tmpAlloc, cluster, optAllocProps->optDist, optAllocProps->nOptNodes);
                    printf(" Topo score = %f\n", tmpAlloc->topoScore);
                    if(!alloc || tmpAlloc->topoScore > alloc->topoScore) {
                        
                        if(alloc){
                        
                            free(alloc->gpus);
                            free(alloc);
                        }

                        alloc = tmpAlloc;
                    }

                    // if allocation is optimal, return
                    if(alloc && (checkAllocOptimalityHomogeneous(alloc, cluster)))
                        return alloc;
                }
            }
            bn ++;
        }

        // if allocation found, return
        if(alloc)
            return alloc;

        eNodes ++;
    }

    // no allocation found
    return nullptr;
}


void getTreeAlloc(vector<vector<unsigned int>>& allocations, vector<unsigned int>& alloc, unsigned int first, unsigned int last, unsigned int req, unsigned int index){

    if(first + index == last)
        return;

    // exclude
    getTreeAlloc(allocations, alloc, first, last, req, index + 1);

    // include
    alloc.push_back(first + index);
    if(alloc.size() == req)
        allocations.push_back(alloc);
    getTreeAlloc(allocations, alloc, first, last, req, index + 1);
    alloc.pop_back();
}

vector<vector<unsigned int>> getAllocationsFatTree(unsigned int first, unsigned int last, unsigned int req){

    // initialize allocations data structures
    vector<vector<unsigned int>> allocations;
    vector<unsigned int> alloc;

    // get all allocations
    getTreeAlloc(allocations, alloc, first, last, req, 0);

    // return allocations
    return allocations;
}

allocation_t *tryFatTreeAllocationHomogeneous(unsigned int n, vector<unsigned int> allocNodes, cluster_t *cluster){

    // allocate memory for possible allocation
    allocation_t *alloc = nullptr;

    vector<unsigned int> gpusVector;
    // check resource availability
    for(auto node : allocNodes){

        // loop over GPUs in node
        unsigned int fGPU = cluster->firstGPUPerNode[node];
        unsigned int nGPUsNode = cluster->nGPUsPerNode[node];

        for(unsigned int i = 0; i < nGPUsNode; i++){

            // add gpu to vector if it is available
            unsigned int gpu = fGPU + i;
            if(cluster->avGPUs[gpu]){
                gpusVector.push_back(gpu);
            }
        }
    }

    // if allocation is valid, store in alloc and return it
    if(gpusVector.size() >= n){
        
        alloc = (allocation_t*)calloc(1,sizeof(allocation_t));
        alloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));
        alloc->nGPUs = n;

        for(unsigned int i = 0; i < n; i++){

            alloc->gpus[i] = gpusVector[i];
        }
    }

    return alloc;
}

allocation_t* findResourcesTopoFatTree(unsigned int n, unsigned int nNodes, cluster_t *cluster, allocation_t *optAllocProps){

    // allocation to return
    allocation_t *alloc = nullptr;
    clusterTopology_t *clusterTopology = &cluster->clusterTopology;
    unsigned int k = clusterTopology->k;
    unsigned int l = clusterTopology->l;
    
    // loop until a feasible allocation is found 
    unsigned int eNodes = nNodes; // try to allocate the minimum number of nodes

    // loop until a feasible allocation is found. Increase the number of nodes until all nodes are used
    while(eNodes <= cluster->N){

        // loop over groups
        unsigned int groupSize = k;

        // increase the group size we are considering to look for the nodes
        while(groupSize < eNodes)
            groupSize *= k;

        // nodes range
        unsigned int fNode, lNode; 

        // loop over groups and try to allocate
        for(unsigned int group = 0; group < cluster->N / groupSize; group++){

            fNode = group * groupSize;
            lNode = group * groupSize + groupSize;

            // start from first node, and check all combinations of eNodes
            vector<vector<unsigned int>> allocations = getAllocationsFatTree(fNode, lNode, eNodes);

            printf(" >> Number of allocations in fat tree = %zu\n", allocations.size());
            for(auto allocNodes : allocations){

                for(unsigned int j = 0; j < allocNodes.size(); j ++){
                    printf("%zu ", allocNodes[j]);
                }

                printf("\n");

                // try to allocate
                allocation_t *tmpAlloc = tryFatTreeAllocationHomogeneous(n, allocNodes, cluster);
                
                if(tmpAlloc){
                    
                    // print allocation
                    printAllocGPUs(tmpAlloc);

                    // compute topology score and check if it is better than the previous
                    computeTopoScore(tmpAlloc, cluster, optAllocProps->optDist, optAllocProps->nOptNodes);
                    printf(" Topo score = %f\n", tmpAlloc->topoScore);
                    if(!alloc || tmpAlloc->topoScore > alloc->topoScore) {
                        
                        if(alloc){
                        
                            free(alloc->gpus);
                            free(alloc);
                        }

                        alloc = tmpAlloc;
                    }

                    // if allocation is optimal, return
                    if(alloc && (checkAllocOptimalityHomogeneous(alloc, cluster)))
                        return alloc;
            
                }
            }
            fflush(stdout);
        }

        // if allocation found, return
        if(alloc)
            return alloc;
        
        printf(" >> Increasing the considered number of nodes!\n");
        eNodes ++;
    }

    // no allocation found
    return nullptr;
}


/*
    Locality-aware resource allocation functions
*/

allocation_t* findResourcesTopoHomogeneous(unsigned int n, cluster_t *cluster, ALLOCATION_PLACEMENT_POLICIES allocPolicy){

    // allocate resources for allocation
    allocation_t *alloc = nullptr;
    
    // number of nodes
    unsigned int nNodes = n / cluster->nGPUsPerNode[0]; // all nodes are homogeneous

    if(n % cluster->nGPUsPerNode[0] != 0) 
        nNodes ++;

    // get optimal locality properties
    allocation_t *optAllocProps = computeOptTopoScoreHomogeneous(n, cluster);

    // try to find the best allocation in a single-node
    if(nNodes == 1){

        // loop over nodes and try to find the optimal allocation, if not, return the best
        for(unsigned int node = 0; node < cluster->N; node++){

            // find best allocation in node
            allocation_t* tmpAlloc = findBestAllocInNode(cluster, node, n);

            // compute locality score if allocation found
            if(tmpAlloc)
                computeTopoScore(tmpAlloc, cluster, optAllocProps->optDist, optAllocProps->nOptNodes);

            // if an allocation exists, check optimality
            if(tmpAlloc && (!alloc || tmpAlloc->topoScore > alloc->topoScore)){

                // new allocation has better locality than the previous one
                alloc = tmpAlloc;
                
                // check optimality
                bool opt = checkAllocOptimalityHomogeneous(alloc, cluster);

                // if optimum, return allocation
                if(opt)
                    return alloc;
            }
            // new allocation is worse than the previous one, reject
            else if(tmpAlloc){

                free(tmpAlloc->gpus);
                free(tmpAlloc);
            }
        }

        // if looking for optimum topology, reject
        if(allocPolicy == e_TOPO_OPT){

            if(alloc){

                free(alloc->gpus);
                free(alloc);
            }

            return nullptr;
        }
    }

    // multiple nodes required or feasible allocation in single-node not found
    // try using multiple nodes
    // if nNodes == 1 and e_TOPO_OPT, already returned
    if(!alloc){

        // we already checked the one node case
        if(nNodes == 1)
            nNodes = 2;

        switch(cluster->clusterTopology.enumTopology){
            case MESH: {

                printf(" Calling findResourcesBestEfforTorus mesh\n");
                break;
            }
            case TORUS: {

                // find allocation in torus
                alloc = findResourcesTopoTorus(n,nNodes,cluster, optAllocProps); //findResourcesBestEffortTorus(n, nNodes, cluster);
                break;
            }
            case FATTREE: {
                
                printf(" >> Looking for topology-aware allocation in a FATTREE\n");
                alloc = findResourcesTopoFatTree(n,nNodes,cluster,optAllocProps);
                break;
            }
        }
        // if allocation is not optimal and we are looking for the optimal, return null
        if(alloc && !checkAllocOptimalityHomogeneous(alloc,cluster) && allocPolicy == e_TOPO_OPT){

            // free allocation
            free(alloc->gpus);
            free(alloc);

            return nullptr;
        }

    }

    free(optAllocProps);

    // return suboptimal allocation
    return alloc; 
}

allocation_t *reconfigureResourcesTopoHomogeneous(job_t *job, allocation_t *prevAlloc, unsigned int n, cluster_t *cluster, ALLOCATION_PLACEMENT_POLICIES allocPolicy){

    // new resource allocation
    allocation_t *alloc = nullptr;

    // get current topo score
    unsigned int prevTopoScore = prevAlloc->topoScore;

    // number of nodes
    unsigned int nNodes = n / cluster->nGPUsPerNode[0]; // all nodes are homogeneous
    if(n % cluster->nGPUsPerNode[0] != 0) 
        nNodes ++;

    // get optimal allocation properties
    allocation_t *optAllocProps = computeOptTopoScoreHomogeneous(n, cluster);

    // expansion or shrinkage
    if(n > prevAlloc->nGPUs || n < prevAlloc->nGPUs){

        // the optimal allocation requires just one node
        if(nNodes == 1){

            // loop over nodes and find one to place the job
            for(unsigned int node = 0; node < cluster->N; node ++){

                // find best allocation in node
                allocation_t *tmpAlloc = findBestAllocInNode(cluster, node, n);

                if(tmpAlloc){
                    
                    // compute the score of the allocation
                    computeTopoScore(tmpAlloc,cluster, optAllocProps->optDist, optAllocProps->nOptNodes);

                    // if it is optimal, return
                    if(checkAllocOptimalityHomogeneous(tmpAlloc, cluster)){

                        // if a previous allocation exists, free memory
                        if(alloc){
                            free(alloc->gpus);
                            free(alloc);
                            free(optAllocProps);
                        }
                        // return optimal allocation
                        return tmpAlloc;
                    }

                    // not optimal, store only if best until now
                    if(!alloc || (alloc && tmpAlloc->topoScore > alloc->topoScore)){

                        // free previous allocation
                        if(alloc){
                            free(alloc->gpus);
                            free(alloc);
                        }

                        // store new allocation
                        alloc = tmpAlloc;
                    }
                }
            }

            // if no optimal allocation found and e_TOPO_OPT, return null, else, look in multiple nodes
            if(allocPolicy == e_TOPO_OPT)
                return nullptr;

            if(alloc)
                return alloc;
        }

        // if nNodes > 1 or in best effort no alloc found in a single-node
        if(!alloc){

            switch(cluster->clusterTopology.enumTopology){
                case MESH: {

                    printf(" Calling findResourcesBestEfforTorus mesh\n");
                    break;
                }
                case TORUS: {

                    // find allocation in torus
                    alloc = findResourcesTopoTorus(n,nNodes,cluster, optAllocProps); //findResourcesBestEffortTorus(n, nNodes, cluster);

                    // if allocation is not optimal and we are looking for the optimal, return null
                    if(alloc && !checkAllocOptimalityHomogeneous(alloc,cluster) && allocPolicy == e_TOPO_OPT)
                        return nullptr;

                    if(alloc && alloc->topoScore > prevAlloc->topoScore)
                        return alloc;

                    break;
                }
                case FATTREE: {

                    printf(" Calling findResourcesBestEfforTorus fatree\n");
                    break;
                }
            }
        }
    }
    else { // {n == prevAlloc->nGPUs}

        // if current allocation is already optimal, do not look for a better placement
        if(checkAllocOptimalityHomogeneous(prevAlloc, cluster)){
        
            return nullptr;
        }

        // single-node
        if(nNodes == 1){
            
            // try to allocate on only one node
            for(unsigned int node = 0; node < cluster->N; node ++){

                allocation_t *tmpAlloc = findBestAllocInNode(cluster, node, n);

                if(tmpAlloc){
                
                    // compute the score of the allocation
                    computeTopoScore(tmpAlloc,cluster, optAllocProps->optDist, optAllocProps->nOptNodes);

                    // if it is optimal, return allocation
                    if(checkAllocOptimalityHomogeneous(tmpAlloc, cluster)){

                        if(alloc){
                            free(alloc->gpus);
                            free(alloc);
                        }
                        return tmpAlloc;
                    }

                    if((!alloc && tmpAlloc->topoScore > prevAlloc->topoScore) || (alloc && tmpAlloc->topoScore > alloc->topoScore)){

                        if(alloc){
                            free(alloc->gpus);
                            free(alloc);
                        }

                        alloc = tmpAlloc;
                    }
                }
            }

            // no optimal found
            if(allocPolicy == e_TOPO_OPT)
                return nullptr;

            if(alloc)
                return alloc;
        }
        // if no feasible allocation, check multi-node
        if(!alloc){

            switch(cluster->clusterTopology.enumTopology){
                case MESH: {

                    printf(" Calling findResourcesBestEfforTorus mesh\n");
                    break;
                }
                case TORUS: {

                    // find allocation in torus
                    alloc = findResourcesTopoTorus(n,nNodes,cluster, optAllocProps); //findResourcesBestEffortTorus(n, nNodes, cluster);
                    break;
                }
                case FATTREE: {

                    // find allocation in fattree
                    alloc = findResourcesTopoFatTree(n,nNodes, cluster, optAllocProps);
                    break;
                }
            }

            // if allocation is not optimal and we are looking for the optimal, return null
            if(alloc && !checkAllocOptimalityHomogeneous(alloc,cluster) && allocPolicy == e_TOPO_OPT)
                return nullptr;

            if(alloc && alloc->topoScore > prevAlloc->topoScore)
                return alloc;
        }
    }

    // deallocate optimal allocation
    free(optAllocProps);

    return nullptr;
}


/*  
    Possible resource allocation methods:
    - Sequential: GPUs are allocated sequentially, as they are found
    - Topology-aware best-effort: allocation is done topology-aware, but it is not necessarily the optimal placement | launch if enough GPUs are available using the best possible topological placement
    - Topology optimal: launch only if the optimal topological score is achievable for the number of GPUs
*/


/* 
    Resource allocation functions for the scheduling and reconfiguration phases
*/

allocation_t *findAllocation(unsigned int N, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;

    printf(" %zu GPUs\n", N);

    switch(simConf->schedAllocationPlace){

        case e_SEQUENTIAL: {

            alloc = findResourcesSequential(N, cluster);
            break;
        }
        // TODO
        case e_TOPO_BEST_EFFORT: {
            
            if(cluster->homogeneous)
                alloc = findResourcesTopoHomogeneous(N, cluster, e_TOPO_BEST_EFFORT);    
            //alloc = findResourcesBestEffortTopoHomogeneous(N, cluster);
            //else
                //alloc = findResourcesBestEffortTopo(N, cluster);
            break;
        }
        case e_TOPO_OPT: {
            
            if(cluster->homogeneous)
                alloc = findResourcesTopoHomogeneous(N, cluster, e_TOPO_OPT);
                //alloc = findResourcesOptTopoHomogeneous(N, cluster);
            //else
                //alloc = findResourcesOptTopo(N, cluster);
            break;
        }
    }

    // sort GPUs in allocation if allocation is found and store nodes of the GPUs
    
    if(alloc){

        //printAllocGPUs(alloc);
        sort(alloc->gpus, alloc->gpus + alloc->nGPUs);
        initializeNodesArray(alloc, cluster);
        //printAllocGPUs(alloc);
    }

    return alloc;
}

allocation_t *allocateReconfigurationResources(job_t *job, allocation_t *prevAlloc, unsigned int n, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;

    switch(simConf->reconfAllocationPlace){

        case e_SEQUENTIAL:
            alloc = reconfigureResourcesSequential(job, prevAlloc, n, cluster);
            break;
        case e_TOPO_BEST_EFFORT:
            deallocateResources(prevAlloc, cluster);
            alloc = reconfigureResourcesTopoHomogeneous(job, prevAlloc, n, cluster, e_TOPO_BEST_EFFORT);
            //alloc = reconfigureResourcesBestEffortTopo(job, prevAlloc, n, cluster);
            allocateResources(prevAlloc, cluster);
            break;
        case e_TOPO_OPT:
            deallocateResources(prevAlloc, cluster);
            alloc = reconfigureResourcesTopoHomogeneous(job, prevAlloc, n, cluster, e_TOPO_OPT); //reconfigureResourcesTopoOpt(job, prevAlloc, n, cluster);
            allocateResources(prevAlloc, cluster);
            break;
    }

    // sort GPUs in allocation if allocation is found and store nodes of the GPUs
    if(alloc){

        sort(alloc->gpus, alloc->gpus + alloc->nGPUs);
        initializeNodesArray(alloc, cluster);
    }

    return alloc;
}



/* 
    Functions to decide how much resources toa allocate 
*/

// allocate the minimum number of resources in the range
allocation_t* allocateResourcesRIGID_min(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = job->minR[0];

    // find resources
    return findAllocation(reqN, cluster, simConf);
    
}

allocation_t* allocateResourcesRIGID_min1(job_t *job, cluster_t *cluster, simulationConf_t *simConf){
    
    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = 1;

    // find resources
    return findAllocation(reqN, cluster, simConf);
}

allocation_t* allocateResourcesRIGID_max(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = job->maxR[0];

    // find resources
    return findAllocation(reqN, cluster, simConf);

}

allocation_t* allocateResourcesRIGID(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = job->rigidR[0];

    // find resources
    return findAllocation(reqN, cluster, simConf);

}

// launch using the maximum possible given the availability
allocation_t* allocateResourcesMOLDABLE_max(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // [TODO]
    return nullptr;
}

allocation_t* allocateResourcesMOLDABLE_maxNode(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // [TODO]
    return nullptr;
}

allocation_t* allocateResourcesTOPO(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // [TODO]
    return nullptr;
}


/* 
    Functions to decide how much resources to assign in reconfigurations 
*/

allocation_t *rcfExpandShrink(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && jobGPUs < job->maxR[0]){
        
        unsigned int nGPUs = jobGPUs * 2;

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        if(nGPUs > job->maxR[0])
            nGPUs = job->maxR[0];

        if(nGPUs == jobGPUs)
            return alloc;

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    else if(jQueue->shrinkCriteria(job) && jobGPUs > job->minR[0]){

        unsigned int nGPUs = (unsigned int)((float)jobGPUs / (float)2);

        if(nGPUs < job->minR[0])
            nGPUs = job->minR[0];

        if(nGPUs == jobGPUs)
            return alloc;

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }

    return alloc;
}

allocation_t *rcfExpand(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && jobGPUs < job->maxR[0]){
        
        unsigned int nGPUs = jobGPUs * 2;

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        if(nGPUs > job->maxR[0])
            nGPUs = job->maxR[0];

        if(nGPUs == jobGPUs)
            return alloc;

        printf("Job %u expanding from %u to %u (nAv = %u)\n", job->jobId, jobGPUs, nGPUs, cluster->nAv);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    
    return alloc;
}

allocation_t *rcfExpandShrinkMigrate(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    
    // TODO
    
    return alloc;
}

allocation_t *rcfExpandShrinkUnlimited(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && cluster->nAv > 0){
        
        // try to double the number of GPUs
        unsigned int nGPUs = jobGPUs * 2;

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    else if(jQueue->shrinkCriteria(job) && jobGPUs > 1){

        unsigned int nGPUs = (unsigned int)((float)jobGPUs / (float)2);

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }

    return alloc;
}

allocation_t *rcfExpandUnlimited(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && cluster->nAv > 0){
        
        // try to double the number of GPUs
        unsigned int nGPUs = jobGPUs * 2;

        printf(" nGPUs = %u, jobGPUs = %u, nAv = %u\n", nGPUs, jobGPUs, cluster->nAv);

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        printf("Job %u expanding (expand unlimited) from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    
    return alloc;
}


allocation_t *rcfExpandShrinkMigrateUnlimited(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    
    // TODO
    
    return alloc;
}