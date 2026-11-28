CC = g++ -g

all: producer consumer

producer:
	$(CC) producer.cpp -o producer -pthread

consumer:
	$(CC) consumer.cpp -o consumer -pthread

clean:
	rm -f producer consumer
	