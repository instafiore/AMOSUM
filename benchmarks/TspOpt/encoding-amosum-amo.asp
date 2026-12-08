{ tour(X,Y) : revenue(X,Y,_) } <= 1 :- city(X).

:- city(Y), tour(X1,Y), tour(X2,Y), X1 != X2.

reachable(Y) :- start(X), tour(X,Y).
reachable(Y) :- reachable(X), tour(X,Y).

:- city(X), not reachable(X).

#amomaximize{ R, X : tour(X,Y), revenue(X,Y,R) [X] }.


