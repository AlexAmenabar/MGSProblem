#include "topologies.hpp"
#include <cstdio>
#include <limits>




/**
Build a 4 GPU or 8 GPU full PCIe node. 
If 4 GPUs, the node has only one CPU. 
If 8 GPUs, the node has two CPU sockets, connected through a [UPI/QPI/Infinity Fabrid]
*/
void buildPCIE_4_8(topology_t *topology, unsigned int node){

    // load information for the node
    unsigned int nGPUsNode = topology->nGPUsNode[node];
    unsigned int **gpusInterconnect = topology->gpusInterconnect[node];
    unsigned int **gpusBandwidthMatrix = topology->gpusBandwidthMatrix[node];
    unsigned int **gpusLatencies = topology->gpusLatencies[node];
    unsigned int **nodeTopoScore = topology->nodeTopoScore[node];

    unsigned int nodeHopLatencyPCIe = topology->nodeHopLatencyPCIe[node];
    unsigned int nodeLinkBandPCIe = topology->nodeLinkBandPCIe[node];
    unsigned int nodeHopLatencyUPI = topology->nodeHopLatencyUPI[node];
    unsigned int bandUPI = topology->nodeLinkBandUPI[node];

    // two hops from any GPU to any other GPU
    for(unsigned int gpu = 0; gpu<nGPUsNode; gpu++){

        for(unsigned int gpu2 = 0; gpu2<nGPUsNode; gpu2++){

            if(gpu != gpu2){

                if(gpu < 4 && gpu2 >= 4 || gpu >= 4 && gpu2 < 4){

                    gpusLatencies[gpu][gpu2] = nodeHopLatencyPCIe * 2 + nodeHopLatencyUPI;
                    gpusBandwidthMatrix[gpu][gpu2] = bandUPI; // UPI limits communication
                    nodeTopoScore[gpu][gpu2] = 3; // different NUMA
                
                }
                else{
            
                    gpusLatencies[gpu][gpu2] = nodeHopLatencyPCIe * gpusInterconnect[gpu][gpu2];
                    gpusBandwidthMatrix[gpu][gpu2] = nodeLinkBandPCIe;
                    nodeTopoScore[gpu][gpu2] = 2;
                }
            }
        }
    }
}

// 2 GPUs - PCIeSwitch - CPU - PCIeSwitch - 2 GPUs
void buildHYBRID_4_8(topology_t *topology, unsigned int node){

    // load information for the node
    unsigned int nGPUsNode = topology->nGPUsNode[node];

    unsigned int **gpusInterconnect = topology->gpusInterconnect[node];
    unsigned int **gpusBandwidthMatrix = topology->gpusBandwidthMatrix[node];
    unsigned int **gpusLatencies = topology->gpusLatencies[node];
    unsigned int **nodeTopoScore = topology->nodeTopoScore[node];

    unsigned int nodeHopLatencyNVLink = topology->nodeHopLatencyNVLink[node];
    unsigned int nodeHopLatencyPCIe = topology->nodeHopLatencyPCIe[node];
    unsigned int nodeLinkBandNVLink = topology->nodeLinkBandNVLink[node];
    unsigned int nodeLinkBandPCIe = topology->nodeLinkBandPCIe[node];
    unsigned int nodeHopLatencyUPI = topology->nodeHopLatencyUPI[node];
    unsigned int bandUPI = topology->nodeLinkBandUPI[node];

    for(unsigned int gpu = 0; gpu<nGPUsNode; gpu++){

        for(unsigned int gpu2 = 0; gpu2<nGPUsNode; gpu2++){
    
            if(gpu != gpu2){

                if(gpu < 4 && gpu2 >= 4 || gpu >= 4 && gpu2 < 4){

                    gpusLatencies[gpu][gpu2] = nodeHopLatencyPCIe * 2 + nodeHopLatencyUPI;
                    gpusBandwidthMatrix[gpu][gpu2] = bandUPI; // UPI limits communication
                    nodeTopoScore[gpu][gpu2] = 3; // different NUMA
                }

                // NVLink cases
                else if((gpu % 2 == 0 && gpu2 == gpu + 1) || (gpu % 2 != 0 && gpu2 == gpu - 1)){

                    gpusLatencies[gpu][gpu2] = nodeHopLatencyNVLink;
                    gpusBandwidthMatrix[gpu][gpu2] = nodeLinkBandNVLink;
                    nodeTopoScore[gpu][gpu2] = 1;
                }
                // PCIe case
                else{

                    gpusLatencies[gpu][gpu2] = nodeHopLatencyPCIe;
                    gpusBandwidthMatrix[gpu][gpu2] = nodeLinkBandPCIe;
                    nodeTopoScore[gpu][gpu2] = 2;
                }
            }
        }
    }
}

void buildNVLINK_4_8(topology_t *topology, unsigned int node){

    // load information for the node
    unsigned int nGPUsNode = topology->nGPUsNode[node];
    unsigned int **gpusInterconnect = topology->gpusInterconnect[node];
    unsigned int **gpusBandwidthMatrix = topology->gpusBandwidthMatrix[node];
    unsigned int **gpusLatencies = topology->gpusLatencies[node];
    unsigned int **nodeTopoScore = topology->nodeTopoScore[node];

    unsigned int nodeHopLatencyNVLink = topology->nodeHopLatencyNVLink[node];
    unsigned int nodeLinkBandNVLink = topology->nodeLinkBandNVLink[node];


    // two hops from any GPU to any other GPU
    for(unsigned int gpu = 0; gpu<nGPUsNode; gpu++){

        for(unsigned int gpu2 = 0; gpu2<nGPUsNode; gpu2++){
    
            if(gpu != gpu2){

                gpusInterconnect[gpu][gpu2] = 1;
                gpusLatencies[gpu][gpu2] = nodeHopLatencyNVLink;
                gpusBandwidthMatrix[gpu][gpu2] = nodeLinkBandNVLink;
                nodeTopoScore[gpu][gpu2] = 1;
            }
        }
    }
}


void buildGPUNodes(topology_t *topology){

    for(unsigned int node = 0; node < topology->N; node ++){

        switch(topology->intraNodeTopo[node]){
            case PCIE_4:
                buildPCIE_4_8(topology, node);
                break;
            case HYBRID_4:
                buildHYBRID_4_8(topology, node);
                break;
            case NVLINK_4:
                buildNVLINK_4_8(topology, node);
                break;
            case PCIE_8:
                buildPCIE_4_8(topology, node);
                break;
            case HYBRID_8:
                buildHYBRID_4_8(topology,node);
                break;
            case NVLINK_8:
                buildNVLINK_4_8(topology, node);
                break;
        }
    }
}