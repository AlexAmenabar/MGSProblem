valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 0 0 1 0 0 outTorusSeq.txt out2TorusSeq.txt reconfTorusSeq.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 1 0 1 0 0 outTorusSeqSeqFCFS.txt out2TorusSeqSeqFCFS.txt reconfTorusSeqSeqFCFS.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 2 0 1 0 0 outTorusSeqSeqUTIL.txt out2TorusSeqSeqUTIL.txt reconfTorusSeqSeqUTIL.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 3 0 1 0 0 outTorusSeqSeqNET.txt out2TorusSeqSeqNET.txt reconfTorusSeqSeqNET.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 4 0 1 0 0 outTorusSeqSeqLS.txt out2TorusSeqSeqLS.txt reconfTorusSeqSeqLS.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 5 0 1 0 0 outTorusSeqSeqWLS.txt out2TorusSeqSeqWLS.txt reconfTorusSeqSeqWLS.txt 10

valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 0 0 1 1 0 outTorusEff.txt out2TorusEff.txt reconfTorusEff.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 1 0 1 1 1 outTorusEffEffFCFS.txt out2TorusEffEffFCFS.txt reconfTorusEffEffFCFS.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 2 0 1 1 1 outTorusEffEffUTIL.txt out2TorusEffEffUTIL.txt reconfTorusEffEffUTIL.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 3 0 1 1 1 outTorusEffEffNET.txt out2TorusEffEffNET.txt reconfTorusEffEffNET.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 4 0 1 1 1 outTorusEffEffLS.txt out2TorusEffEffLS.txt reconfTorusEffEffLS.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 5 0 1 1 1 outTorusEffEffWLS.txt out2TorusEffEffWLS.txt reconfTorusEffEffWLS.txt 10

valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 0 0 1 2 0 outTorusOpt.txt out2TorusOpt.txt reconfTorusOpt.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 1 0 1 2 2 outTorusOptOptFCFS.txt out2TorusOptOptFCFS.txt reconfTorusOptOptFCFS.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 2 0 1 2 2 outTorusOptOptUTIL.txt out2TorusOptOptUTIL.txt reconfTorusOptOptUTIL.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 3 0 1 2 2 outTorusOptOptNET.txt out2TorusOptOptNET.txt reconfTorusOptOptNET.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 4 0 1 2 2 outTorusOptOptLS.txt out2TorusOptOptLS.txt reconfTorusOptOptLS.txt 10
valgrind --leak-check=full ./sim ../workflow2.json ../out_torus_cluster.json 3 0 5 0 1 2 2 outTorusOptOptWLS.txt out2TorusOptOptWLS.txt reconfTorusOptOptWLS.txt 10


bnd run python3 plot.py outTorusSeq.txt reconfTorusSeq.txt torusSeq.png 32
bnd run python3 plot.py outTorusSeqSeqFCFS.txt reconfTorusSeqSeqFCFS.txt torusSeqSeqFCFS.png 32
bnd run python3 plot.py outTorusSeqSeqUTIL.txt reconfTorusSeqSeqUTIL.txt torusSeqSeqUTIL.png 32
bnd run python3 plot.py outTorusSeqSeqNET.txt reconfTorusSeqSeqNET.txt torusSeqSeqNET.png 32
bnd run python3 plot.py outTorusSeqSeqLS.txt reconfTorusSeqSeqLS.txt torusSeqSeqLS.png 32
bnd run python3 plot.py outTorusSeqSeqWLS.txt reconfTorusSeqSeqWLS.txt torusSeqSeqWLS.png 32

bnd run python3 plot.py outTorusEff.txt reconfTorusEff.txt torusEff.png 32
bnd run python3 plot.py outTorusEffEffFCFS.txt reconfTorusEffEffFCFS.txt torusEffEffFCFS.png 32
bnd run python3 plot.py outTorusEffEffUTIL.txt reconfTorusEffEffUTIL.txt torusEffEffUTIL.png 32
bnd run python3 plot.py outTorusEffEffNET.txt reconfTorusEffEffNET.txt torusEffEffNET.png 32
bnd run python3 plot.py outTorusEffEffLS.txt reconfTorusEffEffLS.txt torusEffEffLS.png 32
bnd run python3 plot.py outTorusEffEffWLS.txt reconfTorusEffEffWLS.txt torusEffEffWLS.png 32

bnd run python3 plot.py outTorusOpt.txt reconfTorusOpt.txt torusOpt.png 32
bnd run python3 plot.py outTorusOptOptFCFS.txt reconfTorusOptOptFCFS.txt torusOptOptFCFS.png 32
bnd run python3 plot.py outTorusOptOptUTIL.txt reconfTorusOptOptUTIL.txt torusOptOptUTIL.png 32
bnd run python3 plot.py outTorusOptOptNET.txt reconfTorusOptOptNET.txt torusOptOptNET.png 32
bnd run python3 plot.py outTorusOptOptLS.txt reconfTorusOptOptLS.txt torusOptOptLS.png 32
bnd run python3 plot.py outTorusOptOptWLS.txt reconfTorusOptOptWLS.txt torusOptOptWLS.png 32