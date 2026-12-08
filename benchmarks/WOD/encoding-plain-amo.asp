{ assign(U,T,S) : capable(U,T,_) , time_slot(S) } <= 1 :- unit(U,_).

dependent(X,Y) :- dependent(X,Z), dependent(Z,Y).

:- #sum { D,T,S : assign(U,T,S), task(T,D) } > MaxW, unit(U,MaxW).

:- assign(U1,T1,S1), assign(U2,T2,S2), dependent(T2,T1), S2 <= S1.

#maximize { E,U,T,S : assign(U,T,S), capable(U,T,E) }.


