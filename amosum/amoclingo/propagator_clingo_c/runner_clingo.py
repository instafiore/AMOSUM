from io import StringIO
import json
import math
import subprocess
import tempfile
import time
from typing import Dict, List
import re
import sys
import os
import amosum.amosum_parser as amosum_parser
from amosum import *
import signal

# adding root path
sys.path.append(os.path.abspath(os.path.join(os.path.dirname(__file__), '..')))

import ast
from amosum.amowasp.propagator_wasp_py.runner_wasp import RunnerWasp
from  utility import *
import utility
import settings
from preprocess import *
from datetime import datetime



        

class RunnerClingoCpp(RunnerWasp):
    '''
    This class is meant to run experiments on the AMO sum propagator(s) Clingo using C API
    '''

    SOLVER_EXE = "amosum_cpp"
    

    def __init__(self, parameters: Dict[str, str]) -> None:
        super().__init__(parameters)

    def handleRun(self, run, totalTime, maximizationProblem = False) -> List[Result]:
        eachModelTime = totalTime
        generator = run_and_stream(run)
        results: List[Result] = []
    

        for line in generator:
            # print(f"serialized: {line}")
            if not line.strip(): continue
            resultNew = Result.parse(line)
            if resultNew is None:
                continue
            result = resultNew
            if maximizationProblem:
                endCurrentModelTime = time.time()
                result.cumulativeTime = round(endCurrentModelTime - totalTime,3)
                result.timeModel = round(endCurrentModelTime - eachModelTime, 3)
                eachModelTime = endCurrentModelTime            
            print(result)
            results.append(result)

        if len(results) == 0:
                results.append(Result(None, TIMEOUT_CODE))

        return results
    
    def run(self) -> Result:
        
        location_encoding = self.encoding
        location_instance = self.instance

        print(f"encoding: {location_encoding}") 
        print(f"instance: {location_instance}")

        
        hidden_location_encoding= self.rewrite_file_without_amosum(location_encoding)
        hidden_location_instance= self.rewrite_file_without_amosum(location_instance)

        
        grounded_program, run_command_ground = ground_program(hidden_location_encoding, hidden_location_instance, return_command=True)
        
        run = f"{settings.PROPAGATOR_DIR_LOCATION_CLINGO_C_BIN}/./{RunnerClingoCpp.SOLVER_EXE}\
            -encoding={hidden_location_encoding}\
            -instance={hidden_location_instance} \
            -models={self.num_models} \
            -logfile={self.log_file} \
            -serialize"

        preprocess_map =  preprocess_ground_program(grounded_program)
        for amosum in preprocess_map["amosum_set"]:
            self.registerPropagator(amosum.prop_type, amosum.id)

        propagators_file = None
        if len(preprocess_map["amosum_set"]) > 0:
            fd, propagators_file = tempfile.mkstemp(prefix=".amosum_propagators_", suffix=".txt")
            with os.fdopen(fd, "w") as file:
                file.write(' '.join(self.propagators))
            run += f" -amosum_propagators_file={propagators_file} "

        # print(f"weights: {str(preprocess_map["amosum_mapweights"])}")
        maximization = preprocess_map.get("maximization") # Decomment to have cost only for amomaximize problems
        # weights = preprocess_map["amosum_mapweights"]

     
        print(f"run:\t {run}")

        totalTime = time.time()
        result = None
        
        try:
            result = self.handleRun(run, totalTime, maximization)
        finally:
            if propagators_file is not None:
                os.remove(propagators_file)
        # print(f"Exit code: {result.exitCode}")
        
        return result
