#include <cstdio>
#include <iostream>
#include <cmath>
#include <queue>
#include <limits>
#include <cstdio>

#include "topologies.hpp"

// compile: g++ -g -Iinstances/cJSON -o topologyGen instances/cluster_generator/topologies.cpp instances/cluster_generator/clusterTopologies.cpp instances/cluster_generator/IO.cpp instances/cluster_generator/gpuTopologies.cpp instances/cJSON/cJSON.c -lm 
// execute: ./topologyGen instances/cluster_generator/cluster1_spec.json out_cluster.json


int main(int argc, char* argv[]){

    // laod input paramters
    char *in = argv[1];
    char *out = argv[2];

    // read JSON file
    cJSON *json = readClusterDescription(in);
    topology_t *clusterTopology = parseClusterDescription(json);

    // build topology
    buildTopology(clusterTopology);
    buildGPUNodes(clusterTopology);

    printTopology(clusterTopology, clusterTopology->interconnect);
    printTopology(clusterTopology, clusterTopology->latencies);

    topologyToJSON(clusterTopology, out);

    // storeTopologyInFile();
    //topologyToJSON(&clusterTopology, out);
}