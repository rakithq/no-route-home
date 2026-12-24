# Starts a copy of the program that has no text file. It must end with an error
# that names the file. This needs no window and no graphics card, because the
# program reads the text file first.
#
#   cmake -DPROGRAM_FOLDER=DIR -DPROGRAM=NAME -DWORK_FOLDER=DIR -P missing_text_file.cmake
file(REMOVE_RECURSE "${WORK_FOLDER}")
file(COPY "${PROGRAM_FOLDER}/" DESTINATION "${WORK_FOLDER}")
file(REMOVE "${WORK_FOLDER}/assets/text/en.txt")

execute_process(COMMAND "${WORK_FOLDER}/${PROGRAM}" --screenshot "${WORK_FOLDER}/shell.png"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT status EQUAL 1)
    message(FATAL_ERROR "exit status ${status}, expected 1; output: ${output}")
endif()
if(NOT output MATCHES "assets/text/en\\.txt")
    message(FATAL_ERROR "the output does not name the file: ${output}")
endif()
