all:
	g++ producer.cpp -o producer -pthread -lrt
	g++ consumer.cpp -o consumer -pthread -lrt
