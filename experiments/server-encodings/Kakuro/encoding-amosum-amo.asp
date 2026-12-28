value(1..9).

% Every white cell contains exactly one digit.
1 <= { digit(R,C,V) : value(V) } <= 1 :- cell(R,C).

% Digits do not repeat inside a horizontal or vertical run.
:- run(K,_), value(V), #count{ R,C : digit(R,C,V), in_run(K,R,C) } >= 2.

% The digits of each run add up to its clue.
#amosum{ V : digit(R,C,V), in_run(K,R,C) [(R,C)] } >= T : run(K,T).
:- run(K,T), #sum{ V,R,C : in_run(K,R,C), digit(R,C,V) } > T.


