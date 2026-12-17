#include <allegro.h>
#include <ctype.h>
#include <float.h>
#include <math.h>
#ifdef ALLEGRO_WINDOWS
	#include <winalleg.h>
#endif
#include "beat.h"		//For eof_get_measure()
#include "event.h"
#include "ini_import.h"
#include "ir.h"
#include "main.h"
#include "midi.h"
#include "mix.h"
#include "notes.h"
#include "rs.h"			//For eof_pro_guitar_track_find_effective_fret_hand_position()
#include "song.h"
#include "tuning.h"
#include "utility.h"	//For eof_char_is_hex() and eof_string_is_hexadecimal()
#include "foflc/Lyric_storage.h"
#include "menu/song.h"	//For eof_song_count_non_grid_snapped_notes()
#include "menu/track.h"	//For eof_menu_pro_guitar_track_get_tech_view_state()

#ifdef USEMEMWATCH
#include "memwatch.h"
#endif

#define TEXT_PANEL_BUFFER_SIZE 2047

///Logic to count the number of times a string comparison had to be performed to render the notes panel, to measure optimizations
///#define EOF_NOTES_COUNT
#ifdef EOF_NOTES_COUNT

unsigned long eof_string_comparison_count;	//A counter to be reset at the beginning of rendering a panel
char *strcasestr_spec_count(char *str1,const char *str2)
{
	eof_string_comparison_count++;
	return strcasestr_spec(str1, str2);
}
#define strcasestr_spec(str1, str2) strcasestr_spec_count(str1, str2)

int ustricmp_count(char *s1, char *s2)
{
	eof_string_comparison_count++;
	return ustricmp(s1, s2);
}
#define ustricmp(s1, s2) ustricmp_count(s1, s2)

char *strcasestr_normal_count(char *str1,const char *str2)
{
	eof_string_comparison_count++;
	return strcasestr_normal(str1, str2);
}
#define strcasestr_normal(str1, str2) strcasestr_normal_count(str1, str2)
#endif

char eof_notes_macro_note_occurs_before_millis[50];
char eof_notes_macro_pitched_slide_missing_linknext[50];
char eof_notes_macro_note_starting_on_tone_change[100];
char eof_notes_macro_note_subceeding_fhp[50];
char eof_notes_macro_note_exceeding_fhp[50];
char eof_notes_macro_pitched_slide_missing_end_fret[50];
char eof_notes_macro_bend_missing_strength[50];
char eof_notes_macro_open_note_bend[50];
char eof_notes_macro_tempo_subceeding_number[50];
char eof_notes_macro_tempo_exceeding_number[50];
char eof_notes_macro_fhp_exceeding_number[50];
char eof_notes_macro_note_exceeding_fret[50];
char eof_notes_macro_note_exceeding_diff[50];
char eof_notes_macro_slide_exceeding_fret[50];
char eof_notes_macro_tech_note_missing_target[50];
char eof_notes_macro_technique_missing_sustain[50];
char eof_notes_macro_note_name_maj_conflict[50];
char eof_notes_macro_finger_violations[50];
char eof_notes_macro_finger_violations_reason[60];
char eof_notes_macro_lyric_with_non_ascii[50];
char eof_notes_macro_lyric_extending_outside_line[50];
char eof_notes_macro_lyric_outside_line[50];
char eof_notes_macro_lyric_line_beginning_with_lowercase[50];
char eof_notes_macro_lyric_line_exceeding_length[50];
char eof_notes_macro_lyric_line_contains_unwanted_punct[50];
char eof_notes_macro_harm1_lyric_line_has_overdrive[50];
char eof_notes_macro_harm3_lyric_line[50];
char eof_notes_macro_lyric_not_covered_in_prev_vocal_set[50];
char eof_notes_macro_ir_comments_defined[50];
char eof_notes_macro_invalid_drum_chord_warning[50];
char eof_notes_macro_invalid_drum_chord[50];
char eof_notes_macro_drum_fill_missing_end_note[50];
char eof_notes_macro_coda_error[50];
char eof_notes_macro_coda_error_reason[50];
char eof_notes_macro_coda_position[50];
char eof_notes_macro_bre_error[50];
char eof_notes_macro_bre_error_reason[50];
char eof_notes_inactive_track_has_rs_warnings = 0;
char eof_notes_inactive_track_has_rs_errors = 0;

unsigned long eof_notes_macro_number_non_grid_snapped_notes = 0;	//Stores the number of non-grid snapped notes as determined during the last processing of the %IF_TRACK_HAS_UNSNAPPED_NOTES% macro
int eof_notes_macro_note_subceeding_fhp_result = 0, eof_notes_macro_note_exceeding_fhp_result = 0;	//Allow the results of the IF_ACTIVE_TRACK_RS_ANY_NOTE_SUBCEEDS_FHP and IF_ACTIVE_TRACK_RS_ANY_NON_TAP_NOTE_EXCEEDS_FHP_BY_ macros to be processed together in a combined loop by PREPROCESS_RS_FHP_CHECKS for reduced overhead
unsigned long eof_notes_macro_preprocess_rs_fhp_checks_target_fret = 0;	//Store the parameter to PREPROCESS_RS_FHP_CHECKS_# so if the IF_ACTIVE_TRACK_RS_ANY_NON_TAP_NOTE_EXCEEDS_FHP_BY_# macro is used with a different value, it can be processed again

int eof_notes_macro_slide_exceeding_fret_result = 0, eof_notes_macro_pitched_slide_missing_end_fret_result = 0, eof_notes_macro_pitched_slide_missing_linknext_result = 0;	//Allow the results of the IF_ACTIVE_TRACK_RS_ANY_SLIDES_EXCEED_FRET_#, IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_END_FRET and IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_LINKNEXT macros to be processed together in a combined loop by PREPROCESS_RS_SLIDE_CHECKS_ for reduced overhead
unsigned long eof_notes_macro_preprocess_rs_slide_checks_target_fret = 0;	//Store the parameter to PREPROCESS_RS_SLIDE_CHECKS_# so if the IF_ACTIVE_TRACK_RS_ANY_SLIDES_EXCEED_FRET_# macro is used with a different value, it can be processed again (ie. RS1 limit check versus RS2 limit check)

int eof_notes_macro_bend_missing_strength_result = 0, eof_notes_macro_open_note_bend_result = 0, eof_notes_macro_technique_missing_sustain_result = 0;	//Allow the results of the IF_ACTIVE_TRACK_RS_ANY_BENDS_LACK_STRENGTH_DEFINITION, IF_ACTIVE_TRACK_RS_ANY_OPEN_NOTES_BEND and IF_ACTIVE_TRACK_RS_ANY_TECHNIQUES_MISSING_SUSTAIN macros to be processed together in a combined loop by PREPROCESS_RS_OTHER_TECHNIQUE_CHECKS for reduced overhead

EOF_TEXT_PANEL *eof_create_text_panel(char *filename, int builtin)
{
	EOF_TEXT_PANEL *panel;
	char recoverypath[1024] = {0};

	if(!filename)
		return NULL;	//Invalid parameter

	(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "Creating text panel from file \"%s\"", filename);
	eof_log(eof_log_string, 2);
	if(!exists(filename))
	{	//If the file doesn't exist
		if(builtin)
		{	//If the calling function wanted to recover the file from eof.dat in this scenario
			(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\tRecreating panel file (%s) from eof.dat", filename);
			eof_log(eof_log_string, 1);
			(void) snprintf(recoverypath, sizeof(recoverypath) - 1, "eof.dat#%s", filename);	//The path into eof.dat from which the file should be recovered
			if(!eof_copy_file(recoverypath, filename) || !exists(filename))
			{	//If the file couldn't be recovered from eof.dat
				(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\tCould not recreate panel file (%s) from eof.dat", filename);
				eof_log(eof_log_string, 1);

				return NULL;
			}
		}
	}
	panel = malloc(sizeof(EOF_TEXT_PANEL));
	if(!panel)
		return NULL;	//Couldn't allocate memory

	(void) ustrncpy(panel->filename, filename, sizeof(panel->filename) - 1);	//Copy the input file name
	panel->text = eof_buffer_file(filename, 1, 0);	//Buffer the specified file into memory, appending a NULL terminator
	if(panel->text == NULL)
	{	//Could not buffer file
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "Error loading:  Cannot open input text file:  \"%s\"", strerror(errno));	//Get the Operating System's reason for the failure
		eof_log(eof_log_string, 1);
		free(panel);
		return NULL;
	}

	panel->logged = 0;	//Enable exhaustive logging of this panel's processing for the next frame
	eof_notes_panel_wants_grid_snap_data = 0;
	return panel;
}

void eof_destroy_text_panel(EOF_TEXT_PANEL *panel)
{
	if(panel)
	{
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "Destroying text panel for file \"%s\"", panel->filename);
		eof_log(eof_log_string, 2);
		if(panel->text)
			free(panel->text);
		free(panel);
	}
}

int eof_expand_notes_window_text(char *src_buffer, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long src_index = 0, dest_index = 0, macro_index;
	char src_char, macro[TEXT_PANEL_BUFFER_SIZE+1], expanded_macro[TEXT_PANEL_BUFFER_SIZE+1];
	int macro_status;
	char invert = 0;	//If the first character after a % in the macro is an exclamation point, it will invert the true/false result of any conditional check

	if(!src_buffer || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters

	dest_buffer[0] = '\0';	//Empty the destination buffer
	if(src_buffer[0] == ';')	//A line beginning with a semicolon is a comment
		return 1;
	while((src_buffer[src_index] != '\0') || (dest_index + 1 >= dest_buffer_size))
	{	//Until the end of the source or destination buffer are reached
		invert = 0;	//Reset this status
		src_char = src_buffer[src_index++];	//Read the next character

		if(src_char != '%')
		{	//If this isn't a macro
			dest_buffer[dest_index++] = src_char;	//Append it to the destination buffer
			dest_buffer[dest_index] = '\0';			//Terminate the string so that macro text can be concatenated properly
		}
		else if(src_buffer[src_index] != '%')
		{	//If the next character isn't also a percent sign (to be ignored as padding), parse the content up until the next percent sign and process it as a macro to be expanded
			macro_index = 0;
			if(src_buffer[src_index] == '!')
			{	//If the first character after the opening % is an exclamation point
				src_index++;	//Seek to the next character
				invert = 1;	//Invert the boolean result of this macro if it's a conditional macro
			}
			while(src_buffer[src_index] != '\0')
			{	//Until the end of the source buffer is reached
				src_char = src_buffer[src_index++];	//Read the next character

				if(src_char == '%')
				{	//The closing percent sign of the macro was reached
					macro[macro_index] = '\0';	//Terminate the macro string
					macro_status = eof_expand_notes_window_macro(macro, expanded_macro, TEXT_PANEL_BUFFER_SIZE, panel);	//Convert the macro to static text

					if(macro_status == 1)
					{	//Otherwise if the macro was successfully converted to static text
						strncat(dest_buffer, expanded_macro, dest_buffer_size - strlen(dest_buffer) - 1);	//Append the converted macro text to the destination buffer
						dest_index = strlen(dest_buffer);	//Update the destination buffer index

						if(panel->flush)
						{	//If the flush attribute was set (such as by the %FLUSH% or %BEND% macros), print the current contents of the output buffer and update the print coordinates
							textout_ex(panel->window->screen, font, dest_buffer, panel->xpos, panel->ypos, panel->color, panel->bgcolor);	//Print this line to the screen
							panel->xpos += text_length(font, dest_buffer);	//Increase the print x coordinate by the number of pixels the output buffer took to render
							panel->flush = 0;	//Reset this condition
							if(dest_buffer[0] != '\0')
							{	//If the output buffer wasn't empty
								panel->contentprinted = 1;	//Track this in case no other content for the line is printed
							}
							if(panel->symbol)
							{	//If a symbol font character is to be printed
								dest_buffer[0] = panel->symbol;
								dest_buffer[1] = '\0';	//Build a string containing just that character
								textout_ex(panel->window->screen, eof_symbol_font, dest_buffer, panel->xpos, panel->ypos, panel->color, panel->bgcolor);	//Print this symbol glyph to the screen
								panel->xpos += text_length(eof_symbol_font, dest_buffer);	//Increase the print x coordinate by the number of pixels the glyph took to render
								panel->symbol = 0;
								panel->contentprinted = 1;
							}
							dest_buffer[0] = '\0';	//Empty the destination buffer
							dest_index = 0;
							if(panel->endline)
							{	//If the printing of this line was signaled to end
								panel->endline = 0;	//Reset this condition
								return 1;
							}
							if(panel->endpanel)
							{	//If the printing of this panel was signaled to end
								return 1;
							}
							if(panel->newline)
							{	//If the newline macro caused the output to be flushed
								panel->xpos = 2;		//Move output coordinates to beginning of the next line
								panel->ypos +=12;
								if(panel->this_notice)
									panel->ypos += 3;		//Lower the y coordinate further so that one line of color background doesn't obscure another
								panel->newline = 0;
							}
						}
						break;	//Exit macro parse while loop
					}
					else if((macro_status == 2) || (macro_status == 3))
					{	//If this was a conditional macro
						char *ifptr, *ifnptr, *elseptr, *endifptr, *nextptr;		//Used to track conditional macro handling
						char *eraseptr = NULL;	//Used to erase ELSE condition when the condition was true
						unsigned nested_level = 0;				//Track how many conditional if-else-endif macro levels we're currently nested, so we can make the correct parsing branch
						char nextcondition = 0;					//Tracks whether the next conditional macro is an if (1), an else (2), an endif (3) or none of those (0)
						unsigned long index = src_index;			//Used to iterate through the source buffer for processing macros

						if(invert)
						{	//If an exclamation point is inverting the boolean result
							if(macro_status == 2)
								macro_status = 3;	//Change a true result to false
							else
								macro_status = 2;	//Change a false result to true
						}
						if(!panel->logged)
						{
							if(macro_status == 2)
								(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\t\tFalse%s", invert ? " (negated true)" : "");
							else
								(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\t\tTrue%s", invert ? " (negated false)" : "");
							eof_log(eof_log_string, 3);
						}
						while(1)
						{	//Process conditional macros until the correct branching is handled
							nextcondition = 0;				//Reset this status so that if no conditional macros are found, the while loop can exit
							nextptr = &src_buffer[index];	//Unless another conditional macro is found, this pointer will not advance
							ifptr = strcasestr_spec(&src_buffer[index], "%IF_");		//Search for the next instance of an if conditional macro
							ifnptr = strcasestr_spec(&src_buffer[index], "%!IF_");		//Search for the next instance of an if-not conditional macro
							if(ifnptr)
							{	//If there is an if-not macro
								if(!ifptr)
								{	//If there is not a normal if macro
									ifptr = ifnptr;	//The if-not macro is the next conditional macro
								}
								else if(ifnptr < ifptr)
								{	//If there is a normal if macro, but the if-not macro appears earlier in the string
									ifptr = ifnptr;	//The if-not macro is the next conditional macro
								}
							}
							elseptr = strcasestr_spec(&src_buffer[index], "%ELSE%");	//Search for the next instance of the else conditional macro
							endifptr = strcasestr_spec(&src_buffer[index], "%ENDIF%");	//Search for the next instance of the end of conditional test macro

							//Determine what conditional macro type (IF, ELSE, ENDIF) occurs next
							if(ifptr)
							{	//There is an IF macro after the current position
								if(elseptr)
								{	//There is an IF and an ELSE macro after the current position
									if(endifptr)
									{	//There is an IF, an ELSE and an ENDIF macro after the current position
										if(ifptr < elseptr)
										{	//The IF macro occurs before the ELSE macro
											if(ifptr < endifptr)
											{	//The IF macro occurs before the ENDIF macro
												nextcondition = 1;
											}
											else
											{	//The ENDIF macro occurs before the IF macro
												nextcondition = 3;
											}
										}
										else
										{	//The ELSE macro occurs before the IF macro
											if(elseptr < endifptr)
											{	//The ELSE macro occurs before the ENDIF macro
												nextcondition = 2;
											}
											else
											{	//The ENDIF macro occurs before the ELSE macro
												nextcondition = 3;
											}
										}
									}
									else
									{	//There is an IF and an ELSE macro, but no ENDIF macro, after the current position
										if(ifptr < elseptr)
										{	//The IF macro occurs before the ELSE macro
											nextcondition = 1;
										}
										else
										{	//The ELSE macro occurs before the IF macro
											nextcondition = 2;
										}
									}
								}//There is an IF and an ELSE macro after the current position
								else
								{	//There is no ELSE macro after the current position
									if(endifptr)
									{	//There is an IF and an ENDIF macro after the current position
										if(ifptr < endifptr)
										{	//The IF macro occurs before the ENDIF macro
											nextcondition = 1;
										}
										else
										{	//The ENDIF macro occurs before the IF macro
											nextcondition = 3;
										}
									}
									else
									{	//There is only an IF macro after the current position
										nextcondition = 1;
									}
								}
							}//There is an IF macro after the current position
							else
							{	//There is no IF macro after the current position
								if(elseptr)
								{	//There is an ELSE macro after the current position
									if(endifptr)
									{	//There is an ELSE and an ENDIF macro after the current position
										if(elseptr < endifptr)
										{	//The ELSE macro appears before the ENDIF macro
											nextcondition = 2;
										}
										else
										{	//The ENDIF macro appears before the ELSE macro
											nextcondition = 3;
										}
									}
									else
									{	//There is only an ELSE macro, after the current position
										nextcondition = 2;
									}
								}
								else
								{	//There is no ELSE macro after the current position
									if(endifptr)
									{	//There is only an ENDIF macro after the current position
										nextcondition = 3;
									}
								}
							}//There is no IF macro after the current position

							//Determine if the conditional branching is nesting a level deeper with an IF macro, negating with ELSE macro or ending with ENDIF macro
							if(nextcondition == 0)
							{	//There are no other conditional macros, the line will only run if the last conditional test evaluated as true
								if(macro_status == 2)
								{	//If the test evaluated as false
									return 1;	//The rest of the source buffer is to be skipped
								}
								if((macro_status == 3) && eraseptr)
								{	//If the test evaluated as true, and the corresponding ELSE macro was identified
									//Overwrite the ELSE condition (everything in the line beginning with this ELSE macro instance) with padding
									unsigned long padindex;

									for(padindex = 0; eraseptr[padindex] != '\0'; padindex++)
										eraseptr[padindex] = '%';	//Replace the rest of the line with padding characters
									if(padindex && !panel->logged)
									{
										snprintf(eof_log_string, sizeof(eof_log_string) - 1, "Updated conditional branching:  \"%s\"", src_buffer);
										eof_log(eof_log_string, 3);
									}
								}
								break;	//Exit macro parse while loop
							}
							else if(nextcondition == 1)
							{	//The next conditional macro is an IF macro
								nested_level++;	//The nesting level has increased
								nextptr = ifptr;	//Track the part of the buffer that the next loop iteration will process
							}
							else if(nextcondition == 2)
							{	//The next conditional macro is an ELSE macro
								if((macro_status == 2) && !nested_level)
								{	//If the test evaluated as false, and this is the ELSE macro at the same nesting level
									while(&src_buffer[src_index] != elseptr)	//Seek the main macro processing to this ELSE instance's portion of the line
										src_buffer++;
									break;	//Exit macro parse while loop
								}
								else if((macro_status == 3) && !nested_level)
								{	//If the test evaluated as true, and this is the ELSE macro at the same nesting level
									eraseptr = elseptr - 6;	//Track the pointer at which this ELSE macro begins, so the ELSE portion of the condition can be overwritten with padding if an ENDIF at the same nesting level is reached
								}
								nextptr = elseptr;	//Track the part of the buffer that the next loop iteration will process
							}
							else if(nextcondition == 3)
							{	//The next conditional macro is an ENDIF macro
								if((macro_status == 2) && !nested_level)
								{	//If the test evaluated as false, and this is the ENDIF macro at the same nesting level
									while(&src_buffer[src_index] != endifptr)	//Seek the main macro processing to this ENDIF instance's portion of the line
										src_buffer++;
									break;	//Exit macro parse while loop
								}
								else if((macro_status == 3) && !nested_level)
								{	//If the test evaluated as true, and this is the ENDIF macro at the same nesting level
									if(eraseptr)
									{	//If the corresponding ELSE macro was identified
										//OVERWRITE the ELSE condition (everything from the beginning of this ELSE macro instance to the beginning of the matching ENDIF instance) with padding
										unsigned long padindex;

										for(padindex = 0; &eraseptr[padindex] < endifptr - 7; padindex++)
											eraseptr[padindex] = '%';	//Replace all characters from the %ELSE% macro up until the beginning of this %ENDIF% macro instance with padding characters
										if(padindex && !panel->logged)
										{
											snprintf(eof_log_string, sizeof(eof_log_string) - 1, "Updated conditional branching:  \"%s\"", src_buffer);
											eof_log(eof_log_string, 3);
										}
										break;	//Exit macro parse while loop
									}
								}

								if(nested_level)
									nested_level--;	//The nesting level has decreased

								nextptr = endifptr;	//Track the part of the buffer that the next loop iteration will process
							}
							while(nextptr > &src_buffer[index])	//Seek the conditional macro processing to the next conditional macro
								index++;
						}//Process conditional macros until the correct branching is handled
						break;	//Exit macro parse while loop
					}//If this was a conditional macro
					else
					{	//Macro failed to convert
						snprintf(dest_buffer, dest_buffer_size, "Unrecognized macro \"%s\"", macro);
						eof_log(dest_buffer, 3);
						return 1;
					}
				}//The closing percent sign of the macro was reached
				else
				{
					macro[macro_index++] = src_char;	//Append it to the macro buffer
				}
			}//Until the end of the source buffer is reached
		}//If the next character isn't also a percent sign (to be ignored as padding), parse the content up until the next percent sign and process it as a macro to be expanded
	}//Until the end of the source or destination buffer are reached

	dest_buffer[dest_index] = '\0';	//Terminate the destination buffer

	return 1;
}

int eof_expand_notes_window_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long tracknum, tracksize, ctr, ctr2, bitmask, pixelcount, count = 0;
	char album_art_filename[1024];
	char *count_string, *color_string;
	EOF_PRO_GUITAR_TRACK *tp = NULL;
	unsigned long min = 0;
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded


	///CONDITIONAL MACROS
	///The conditional macro handling requires that all conditional macros other than %ELSE% and %ENDIF% begin with %IF_
	if(strcasestr_normal(macro, "IF_") == macro)
	{	//If this macro begins with "IF_" (case insensitive), it is a conditional macro
		return eof_expand_notes_window_conditional_macro(macro, dest_buffer, dest_buffer_size, panel);	//Let the conditional macro processing function handle it
	}

	///SEEK EXPANSION MACROS
	if(strcasestr_spec(macro, "SEEK_"))
	{	//If this macro contains "SEEK_"
		return eof_expand_notes_window_seek_macro(macro, dest_buffer, dest_buffer_size, panel);	//Let the seek macro processing function handle it
	}

	///ROCKSMITH EXPANSION MACROS
	if(strcasestr_spec(macro, "RS_"))
	{	//If this macro contains "RS_"
		return eof_expand_notes_window_rs_macro(macro, dest_buffer, dest_buffer_size, panel);		//Let the Rocksmith macro processing function handle it
	}

	///LYRIC EXPANSION MACROS
	if(strcasestr_spec(macro, "_LYRIC"))
	{	//If this macro contains "_LYRIC"
		return eof_expand_notes_window_lyric_macro(macro, dest_buffer, dest_buffer_size, panel);	//Let the lyric macro processing function handle it
	}

	///COUNT EXPANSION MACROS
	if(strcasestr_spec(macro, "_COUNT"))
	{	//If this macro contains "_COUNT"
		return eof_expand_notes_window_count_macro(macro, dest_buffer, dest_buffer_size, panel);	//Let the count macro processing function handle it
	}

	if(eof_selected_beat >= eof_song->beats)
		eof_selected_beat = 0;	//If eof_selected_beat had become invalid, select the first beat
	tracknum = eof_song->track[eof_selected_track]->tracknum;
	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	if(eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		tp = eof_song->pro_guitar_track[tracknum];	//If the active track is a pro guitar track, cache the pointer to the track data

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	//Resumes normal macro parsing after a failed conditional macro test
	if(!ustricmp(macro, "ENDIF"))
	{
		dest_buffer[0] = '\0';
		return 1;
	}


	///CONTROL MACROS
	//Allow a blank line to be printed
	if(!ustricmp(macro, "EMPTY"))
	{
		dest_buffer[0] = '\0';
		panel->allowempty = 1;	//Signal this to the calling function
		return 1;
	}

	//Move the text output up one pixel
	if(!ustricmp(macro, "MOVE_UP_ONE_PIXEL"))
	{
		dest_buffer[0] = '\0';
		if(panel->ypos)
			panel->ypos--;	//Update the y coordinate for Notes panel printing
		return 1;
	}

	//Move the text output up by a given number of pixels
	count_string = strcasestr_spec(macro, "MOVE_UP_PIXELS_");	//Get a pointer to the text that would be the pixel count
	if(count_string)
	{	//If the macro is this string
		if(eof_read_macro_number(count_string, &pixelcount))
		{	//If the pixel count was successfully parsed
			dest_buffer[0] = '\0';
			if(panel->ypos)
				panel->ypos -= pixelcount;	//Update the y coordinate for Notes panel printing
			return 1;
		}
	}

	//Move the text output down one pixel
	if(!ustricmp(macro, "MOVE_DOWN_ONE_PIXEL"))
	{
		dest_buffer[0] = '\0';
		panel->ypos++;	//Update the y coordinate for Notes panel printing
		return 1;
	}

	//Move the text output down by a given number of pixels
	count_string = strcasestr_spec(macro, "MOVE_DOWN_PIXELS_");		//Get a pointer to the text that would be the pixel count
	if(count_string)
	{	//If the macro is this string
		if(eof_read_macro_number(count_string, &pixelcount))
		{	//If the pixel count was successfully parsed
			dest_buffer[0] = '\0';
			panel->ypos += pixelcount;	//Update the y coordinate for Notes panel printing
			return 1;
		}
	}

	//Move the text output left one pixel
	if(!ustricmp(macro, "MOVE_LEFT_ONE_PIXEL"))
	{
		dest_buffer[0] = '\0';
		if(panel->xpos)
			panel->xpos--;	//Update the x coordinate for Notes panel printing
		return 1;
	}

	//Move the text output left by a given number of pixels
	count_string = strcasestr_spec(macro, "MOVE_LEFT_PIXELS_");	//Get a pointer to the text that would be the pixel count
	if(count_string)
	{	//If the macro is this string
		if(eof_read_macro_number(count_string, &pixelcount))
		{	//If the pixel count was successfully parsed
			dest_buffer[0] = '\0';
			if(panel->xpos >= pixelcount)
				panel->xpos -= pixelcount;	//Update the x coordinate for Notes panel printing
			return 1;
		}
	}

	//Move the text output left one pixel
	if(!ustricmp(macro, "MOVE_RIGHT_ONE_PIXEL"))
	{
		dest_buffer[0] = '\0';
		panel->xpos++;	//Update the x coordinate for Notes panel printing
		return 1;
	}

	//Move the text output right by a given number of pixels
	count_string = strcasestr_spec(macro, "MOVE_RIGHT_PIXELS_");	//Get a pointer to the text that would be the pixel count
	if(count_string)
	{
		if(eof_read_macro_number(count_string, &pixelcount))
		{	//If the pixel count was successfully parsed
			dest_buffer[0] = '\0';
			panel->xpos += pixelcount;	//Update the x coordinate for Notes panel printing
			return 1;
		}
	}

	//Print the current content of the destination buffer, then resume parsing macros in that line
	if(!ustricmp(macro, "FLUSH"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		return 1;
	}

	//Change the printed text color
	color_string = strcasestr_spec(macro, "TEXT_COLOR_");		//Get a pointer to the text that is expected to be the color name
	if(color_string)
	{
		int newcolor;

		if(eof_read_macro_color(color_string, &newcolor))
		{	//If the color was successfully parsed
			dest_buffer[0] = '\0';
			panel->color = newcolor;
			panel->definedcolor = newcolor;	//This will be the permanent text color in effect until it is overridden
			return 1;
		}
	}

	//Clear the printed text background color
	if(strcasestr_spec(macro, "TEXT_BACKGROUND_COLOR_NONE"))
	{
		dest_buffer[0] = '\0';
		panel->bgcolor = -1;
		panel->definedbgcolor = -1;	//This will be the permanent background color in effect until it is overridden
		return 1;
	}

	//Change the printed text background color
	color_string = strcasestr_spec(macro, "TEXT_BACKGROUND_COLOR_");	//Get a pointer to the text that is expected to be the color name
	if(color_string)
	{
		int newcolor;

		if(eof_read_macro_color(color_string, &newcolor))
		{	//If the color was successfully parsed
			dest_buffer[0] = '\0';
			panel->bgcolor = newcolor;
			panel->definedbgcolor = newcolor;	//This will be the permanent background color in effect until it is overridden
			return 1;
		}
	}

	//End printing of the current line
	if(!ustricmp(macro, "ENDLINE"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->endline = 1;
		return 1;
	}

	//End printing of the entire panel
	if(!ustricmp(macro, "ENDPANEL"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->endpanel = 1;
		return 1;
	}

	//Reset x position to left edge and move down one line
	if(!ustricmp(macro, "NEWLINE"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->newline = 1;
		panel->allowempty = 0;
		return 1;
	}

	//Change time print format to milliseconds
	if(!ustricmp(macro, "TIME_FORMAT_MS"))
	{
		dest_buffer[0] = '\0';
		panel->timeformat = 0;
		return 1;
	}

	//Change time print format to mm:ss.ms
	if(!ustricmp(macro, "TIME_FORMAT_MM_SS_MS"))
	{
		dest_buffer[0] = '\0';
		panel->timeformat = 1;
		return 1;
	}

	//Change text printing to white text on red background until the end of the current notes panel line
	if(!ustricmp(macro, "DISPLAY_ERROR"))
	{
		dest_buffer[0] = '\0';
		panel->color = eof_color_notes_panel_error_fg;
		panel->bgcolor = eof_color_notes_panel_error_bg;
		panel->this_notice = 1;	//Ensure the next printed line is a few pixels lower to avoid obscuring text with solid background color
		if(!panel->last_notice)
			panel->ypos += 3;	//If the previous line rendered as normal text, lower the y coordinate further so that this notice's color background doesn't obscure the former
		return 1;
	}

	//Change text printing to black text on yellow background until the end of the current notes panel line
	if(!ustricmp(macro, "DISPLAY_WARNING"))
	{
		dest_buffer[0] = '\0';
		panel->color = eof_color_notes_panel_warning_fg;
		panel->bgcolor = eof_color_notes_panel_warning_bg;
		panel->this_notice = 1;	//Ensure the next printed line is a few pixels lower to avoid obscuring text with solid background color
		if(!panel->last_notice)
			panel->ypos += 3;	//If the previous line rendered as normal text, lower the y coordinate further so that this notice's color background doesn't obscure the former
		return 1;
	}

	//Change text printing to black text on green background until the end of the current notes panel line
	if(!ustricmp(macro, "DISPLAY_SUCCESS"))
	{
		dest_buffer[0] = '\0';
		panel->color = eof_color_notes_panel_success_fg;
		panel->bgcolor = eof_color_notes_panel_success_bg;
		panel->this_notice = 1;	//Ensure the next printed line is a few pixels lower to avoid obscuring text with solid background color
		if(!panel->last_notice)
			panel->ypos += 3;	//If the previous line rendered as normal text, lower the y coordinate further so that this notice's color background doesn't obscure the former
		return 1;
	}

	//Change text printing to yellow text on blue background until the end of the current notes panel line
	if(!ustricmp(macro, "DISPLAY_ALERT"))
	{
		dest_buffer[0] = '\0';
		panel->color = eof_color_notes_panel_alert_fg;
		panel->bgcolor = eof_color_notes_panel_alert_bg;
		panel->this_notice = 1;	//Ensure the next printed line is a few pixels lower to avoid obscuring text with solid background color
		if(!panel->last_notice)
			panel->ypos += 3;	//If the previous line rendered as normal text, lower the y coordinate further so that this notice's color background doesn't obscure the former
		return 1;
	}


	///SYMBOL MACROS
	//Percent sign
	if(!ustricmp(macro, "PERCENT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%%");
		return 1;
	}

	//Bend character
	if(!ustricmp(macro, "BEND"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'a';	//In the symbols font, a is the bend character
		return 1;
	}

	//Harmonic character
	if(!ustricmp(macro, "HARMONIC"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'b';	//In the symbols font, b is the harmonic character
		return 1;
	}

	//Down strum character
	if(!ustricmp(macro, "DOWNSTRUM"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'c';	//In the symbols font, c is the down strum character
		return 1;
	}

	//Up strum character
	if(!ustricmp(macro, "UPSTRUM"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'd';	//In the symbols font, d is the up strum character
		return 1;
	}

	//Tremolo character
	if(!ustricmp(macro, "TREMOLO"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'e';	//In the symbols font, e is the tremolo character
		return 1;
	}

	//Pinch harmonic character
	if(!ustricmp(macro, "PHARMONIC"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'f';	//In the symbols font, f is the pinch harmonic character
		return 1;
	}

	//Linknext character
	if(!ustricmp(macro, "LINKNEXT"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'g';	//In the symbols font, f is the linknext indicator
		return 1;
	}

	//Unpitched slide up character
	if(!ustricmp(macro, "USLIDEUP"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'i';	//In the symbols font, i is the unpitched slide up indicator
		return 1;
	}

	//Unpitched slide down character
	if(!ustricmp(macro, "USLIDEDOWN"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'j';	//In the symbols font, j is the unpitched slide down indicator
		return 1;
	}

	//Stop character
	if(!ustricmp(macro, "STOP"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'k';	//In the symbols font, k is the stop status indicator
		return 1;
	}

	//Pre-bend character
	if(!ustricmp(macro, "PREBEND"))
	{
		dest_buffer[0] = '\0';
		panel->flush = 1;
		panel->symbol = 'l';	//In the symbols font, l is the pre-bend character
		return 1;
	}


	///EXPANSION MACROS
	//Track name
	if(!ustricmp(macro, "TRACK_NAME"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_song->track[eof_selected_track]->name);
		return 1;
	}

	//Track alternate name
	if(!ustricmp(macro, "TRACK_ALT_NAME"))
	{
		if((eof_song->track[eof_selected_track]->flags & EOF_TRACK_FLAG_ALT_NAME) && (eof_song->track[eof_selected_track]->altname[0] != '\0'))
			snprintf(dest_buffer, dest_buffer_size, "%s", eof_song->track[eof_selected_track]->altname);
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Track difficulty level
	if(!ustricmp(macro, "TRACK_DIFFICULTY"))
	{
		if(eof_song->track[eof_selected_track]->difficulty == 0xFF)
			snprintf(dest_buffer, dest_buffer_size, "(Unset)");
		else
			snprintf(dest_buffer, dest_buffer_size, "%u", eof_song->track[eof_selected_track]->difficulty);
		return 1;
	}

	//Track secondary difficulty level (pro drums, harmonies)
	if(!ustricmp(macro, "TRACK_SECONDARY_DIFFICULTY"))
	{
		if(eof_selected_track == EOF_TRACK_DRUM)
		{	//Write the difficulty string to display for pro drums
			if(((eof_song->track[EOF_TRACK_DRUM]->flags & 0x0F000000) >> 24) != 0x0F)
			{	//If the pro drum difficulty is defined
				(void) snprintf(dest_buffer, dest_buffer_size, "(Pro: %lu)", (eof_song->track[EOF_TRACK_DRUM]->flags & 0x0F000000) >> 24);	//Mask out the low nibble of the high order byte of the drum track's flags (pro drum difficulty)
			}
			else
			{
				(void) snprintf(dest_buffer, dest_buffer_size, "(Pro: Unset)");
			}
		}
		else if(eof_selected_track == EOF_TRACK_VOCALS)
		{	//Write the difficulty string to display for vocal harmony
			if(((eof_song->track[EOF_TRACK_VOCALS]->flags & 0x0F000000) >> 24) != 0x0F)
			{	//If the harmony difficulty is defined
				(void) snprintf(dest_buffer, dest_buffer_size, "(Harmony: %lu)", (eof_song->track[EOF_TRACK_VOCALS]->flags & 0x0F000000) >> 24);	//Mask out the high order byte of the vocal track's flags (harmony difficulty)
			}
			else
			{
				(void) snprintf(dest_buffer, dest_buffer_size, "(Harmony: Unset)");
			}
		}
		else
		{	//There is no secondary difficulty for the active track
			dest_buffer[0] = '\0';	//Empty the output buffer
		}
		return 1;
	}

	//Track solo note stats
	if(!ustricmp(macro, "TRACK_SOLO_NOTE_STATS"))
	{
		unsigned long solocount, max = 0;

		count = eof_notes_panel_count_section_stats(EOF_SOLO_SECTION, &min, &max, eof_note_type);
		solocount = eof_get_num_solos(eof_song, eof_selected_track);	//Redundantly check that this isn't zero to resolve a false positive in Coverity

		if(count && solocount)
		{	//If there are any solo notes in the active track
			snprintf(dest_buffer, dest_buffer_size, "%lu/%lu/%.2f (min/max/mean)", min, max, (double)count / solocount);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Track star power note stats
	if(!ustricmp(macro, "TRACK_SP_NOTE_STATS"))
	{
		unsigned long max = 0, spcount;

		count = eof_notes_panel_count_section_stats(EOF_SP_SECTION, &min, &max, eof_note_type);
		spcount = eof_get_num_star_power_paths(eof_song, eof_selected_track);	//Redundantly check that this isn't zero to resolve a false positive in Coverity

		if(count && spcount)
		{	//If there are any star power notes in the active track
			snprintf(dest_buffer, dest_buffer_size, "%lu/%lu/%.2f (min/max/mean)", min, max, (double)count/spcount);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Track slider note stats
	if(!ustricmp(macro, "TRACK_SLIDER_NOTE_STATS"))
	{
		unsigned long slidercount, max = 0;

		count = eof_notes_panel_count_section_stats(EOF_SLIDER_SECTION, &min, &max, eof_note_type);
		slidercount = eof_get_num_sliders(eof_song, eof_selected_track);	//Redundantly check that this isn't zero to resolve a false positive in Coverity

		if(count && slidercount)
		{	//If there are any solo notes in the active track
			snprintf(dest_buffer, dest_buffer_size, "%lu/%lu/%.2f (min/max/mean)", min, max, (double)count / slidercount);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Metronome status
	if(!ustricmp(macro, "METRONOME_STATUS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_mix_metronome_enabled ? "On" : "Off");
		return 1;
	}

	//Claps status
	if(!ustricmp(macro, "CLAPS_STATUS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_mix_claps_enabled ? "On" : "Off");
		return 1;
	}

	//Vocal tones status
	if(!ustricmp(macro, "VOCAL_TONES_STATUS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_mix_vocal_tones_enabled ? "On" : "Off");
		return 1;
	}

	//MIDI tones status
	if(!ustricmp(macro, "MIDI_TONES_STATUS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_mix_midi_tones_enabled ? "On" : "Off");
		return 1;
	}

	//Selected beat
	if(!ustricmp(macro, "SELECTED_BEAT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%lu", eof_selected_beat);
		return 1;
	}

	//Selected beat tempo
	if(!ustricmp(macro, "SELECTED_BEAT_TEMPO"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%f", 60000000.0 / (double)eof_song->beat[eof_selected_beat]->ppqn);
		return 1;
	}

	//Hover beat
	if(!ustricmp(macro, "HOVER_BEAT"))
	{
		if(eof_beat_num_valid(eof_song, eof_hover_beat))
			snprintf(dest_buffer, dest_buffer_size, "%lu", eof_hover_beat);
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Key signature
	if(!ustricmp(macro, "SELECTED_BEAT_KEY_SIGNATURE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s maj (%s min)", eof_get_key_signature(eof_song, eof_selected_beat, 1, 0), eof_get_key_signature(eof_song, eof_selected_beat, 1, 1));
		return 1;
	}

	//Selected beat position
	if(!ustricmp(macro, "SELECTED_BEAT_POS"))
	{
		if(!panel->timeformat)
		{	//If timestamps are to be printed in milliseconds
			snprintf(dest_buffer, dest_buffer_size, "%f", eof_song->beat[eof_selected_beat]->fpos);
		}
		else
		{
			double dms;
			unsigned umin, usec;

			dms = fmod(eof_song->beat[eof_selected_beat]->fpos, 1000.0);
			eof_build_mmssms_string(eof_song->beat[eof_selected_beat]->pos, &umin, &usec, NULL, NULL);
			snprintf(dest_buffer, dest_buffer_size, "%02u:%02u.%f", umin, usec, dms);
		}
		return 1;
	}

	//Selected beat's measure number
	if(!ustricmp(macro, "SELECTED_BEAT_MEASURE"))
	{
		if(eof_song->beat[eof_selected_beat]->has_ts)
			snprintf(dest_buffer, dest_buffer_size, "%ld", eof_selected_measure);
		else
			snprintf(dest_buffer, dest_buffer_size, "(TS undef)");

		return 1;
	}

	//Selected beat's position in measure
	if(!ustricmp(macro, "BEAT_POSITION_IN_MEASURE"))
	{
		if(eof_song->beat[eof_selected_beat]->has_ts)
			snprintf(dest_buffer, dest_buffer_size, "(Beat %d/%d)", eof_beat_in_measure + 1, eof_beats_in_measure);
		else
			snprintf(dest_buffer, dest_buffer_size, "(TS undef)");
		return 1;
	}

	//Selected note/lyric
	if(!ustricmp(macro, "SELECTED_NOTE"))
	{
		if(eof_selection.current < tracksize)
			snprintf(dest_buffer, dest_buffer_size, "%lu", eof_selection.current);
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected note/lyric position
	if(!ustricmp(macro, "SELECTED_NOTE_POS"))
	{
		if(eof_selection.current < tracksize)
			eof_notes_panel_print_time(eof_get_note_pos(eof_song, eof_selected_track, eof_selection.current), dest_buffer, panel->timeformat);	//Print in the current time format
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected note/lyric position
	if(!ustricmp(macro, "SELECTED_NOTE_LENGTH"))
	{
		if(eof_selection.current < tracksize)
			snprintf(dest_buffer, dest_buffer_size, "%ld", eof_get_note_length(eof_song, eof_selected_track, eof_selection.current));
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected note/lyric position
	if(!ustricmp(macro, "SELECTED_NOTE_END_POS"))
	{
		if(eof_selection.current < tracksize)
			snprintf(dest_buffer, dest_buffer_size, "%lu", eof_get_note_pos(eof_song, eof_selected_track, eof_selection.current) + eof_get_note_length(eof_song, eof_selected_track, eof_selection.current));
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected note/lyric name/text
	if(!ustricmp(macro, "SELECTED_NOTE_NAME"))
	{
		if(eof_selection.current < tracksize)
			snprintf(dest_buffer, dest_buffer_size, "%s", eof_get_note_name(eof_song, eof_selected_track, eof_selection.current));
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected note/lyric value/tone
	if(!ustricmp(macro, "SELECTED_NOTE_VALUE"))
	{
		if(eof_selection.current < tracksize)
			snprintf(dest_buffer, dest_buffer_size, "%d", eof_get_note_note(eof_song, eof_selected_track, eof_selection.current));
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected note/lyric flags
	if(!ustricmp(macro, "SELECTED_NOTE_FLAGS"))
	{
		if(eof_selection.current < tracksize)
			snprintf(dest_buffer, dest_buffer_size, "%lu", eof_get_note_flags(eof_song, eof_selected_track, eof_selection.current));
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Hover note
	if(!ustricmp(macro, "HOVER_NOTE"))
	{
		if(eof_hover_note >= 0)
			snprintf(dest_buffer, dest_buffer_size, "%d", eof_hover_note);
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected pro guitar note fretting
	if(!ustricmp(macro, "PRO_GUITAR_NOTE_FRETTING"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			if(tp)
			{	//If a pro guitar track is active
				char fret_string[30];

				if(eof_get_pro_guitar_note_fret_string(tp, eof_selection.current, fret_string, 1))
				{	//If the note's frets can be represented in string format
					snprintf(dest_buffer, dest_buffer_size, "%s", fret_string);
					return 1;
				}
				else
				{
					snprintf(dest_buffer, dest_buffer_size, "(Error)");
					return 1;
				}
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Pro guitar selected chord name lookup
	if(!ustricmp(macro, "SELECTED_CHORD_NAME_LOOKUP"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			if(tp)
			{	//If a pro guitar track is active
				unsigned long matchcount;
				char chord_match_string[30] = {0};
				int scale = 0, chord = 0, isslash = 0, bassnote = 0;
				char **effective_note_names = eof_note_names;	//By default, use whichever sharp/flat preference the user has in effect
				char **effective_slash_note_names = eof_slash_note_names;
				char ks;	//Stores the key signature in effect at the note's position

				matchcount = eof_count_chord_lookup_matches(tp, eof_selected_track, eof_selection.current);
				if(matchcount)
				{	//If there's at least one chord lookup match, obtain the user's selected match
					eof_lookup_chord(tp, eof_selected_track, eof_selection.current, &scale, &chord, &isslash, &bassnote, eof_selected_chord_lookup, 1);	//Run a cache-able lookup
					scale %= 12;	//Ensure this is a value from 0 to 11
					bassnote %= 12;
					if(matchcount > 1)
					{	//If there's more than one match
						(void) snprintf(chord_match_string, sizeof(chord_match_string) - 1, " (match %lu/%lu)", eof_selected_chord_lookup + 1, matchcount);
					}
					if(eof_get_effective_ks(eof_song, &ks, eof_get_note_pos(eof_song, eof_selected_track, eof_selection.current)))
					{	//If there is a key signature in effect at the selected note's position, use the sharp/flat accidentals corresponding to that scale
						if(ks < 0)
						{
							effective_note_names = eof_note_names_flat;	//A key using flat note names is in use
							effective_slash_note_names = eof_slash_note_names_flat;
						}
						else if(ks > 0)
						{
							effective_note_names = eof_note_names_sharp;	//A key using sharp note names is in use
							effective_slash_note_names = eof_slash_note_names_sharp;
						}
					}
					if(!isslash)
					{	//If it's a normal chord
						snprintf(dest_buffer, dest_buffer_size, "[%s%s]%s", effective_note_names[scale], eof_chord_names[chord].chordname, chord_match_string);
					}
					else
					{	//If it's a slash chord
						snprintf(dest_buffer, dest_buffer_size, "[%s%s%s]%s", effective_note_names[scale], eof_chord_names[chord].chordname, effective_slash_note_names[bassnote], chord_match_string);
					}

					return 1;
				}
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected pro guitar note fingering
	if(!ustricmp(macro, "PRO_GUITAR_NOTE_FINGERING"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			if(tp)
			{	//If a pro guitar track is active
				char finger_string[30] = {0};

				if(eof_get_note_eflags(eof_song, eof_selected_track, eof_selection.current) & EOF_PRO_GUITAR_NOTE_EFLAG_FINGERLESS)
				{	//If this note has fingerless status
					snprintf(dest_buffer, dest_buffer_size, "None");
				}
				else if(eof_get_pro_guitar_note_finger_string(tp, eof_selection.current, finger_string))
				{	//If the note's fingering can be represented in string format
					snprintf(dest_buffer, dest_buffer_size, "%s", finger_string);
				}
				else
				{
					snprintf(dest_buffer, dest_buffer_size, "(Error)");
				}

				return 1;
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected pro guitar note tones
	if(!ustricmp(macro, "PRO_GUITAR_NOTE_TONES"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			if(tp)
			{	//If a pro guitar track is active
				char tone_string[30] = {0};

				if(eof_get_pro_guitar_note_tone_string(tp, eof_selection.current, tone_string))
				{	//If the note's tones can be represented in string format
					snprintf(dest_buffer, dest_buffer_size, "%s", tone_string);
				}
				else
				{
					snprintf(dest_buffer, dest_buffer_size, "(Error)");
				}

				return 1;
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Selected pro guitar note MIDI tones
	if(!ustricmp(macro, "PRO_GUITAR_NOTE_MTONES"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			if(tp)
			{	//If a pro guitar track is active
				char temp[10];
				unsigned char pitchmask, pitches[6] = {0};

				dest_buffer[0] = '\0';	//Empty this string
				pitchmask = eof_get_midi_pitches(eof_song, eof_selected_track, eof_selection.current, pitches, 0);	//Determine how many exportable pitches this note/lyric has, treating string mutes as open notes
				for(ctr = 0, bitmask = 1; ctr < tp->numstrings; ctr++, bitmask <<= 1)
				{	//For each of the track's usable strings
					if(pitchmask & bitmask)
					{	//If this string has a pitch
						snprintf(temp, sizeof(temp) - 1, "%s%u", ctr ? "," : "", pitches[ctr]);
					}
					else
					{
						snprintf(temp, sizeof(temp) - 1, "_");
					}
					strncat(dest_buffer, temp, dest_buffer_size - strlen(dest_buffer) - 1);	//Append the tone information
				}
			}
		}
		return 1;
	}

	//Selected note NPS
	if(!ustricmp(macro, "SELECTED_NOTE_NPS"))
	{
		unsigned long start = 0, end = 0, selected = 0;

		if(eof_get_selected_note_range(&start, &end, 0))
		{	//If at least one note is selected
			for(ctr = start; ctr <= end; ctr++)
			{	//For each note index between the first and last selected notes
				if(eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type)
				{	//If the note is in the active difficulty
					selected++;	//Count how many notes are actively selected or passively select (exist between first and last actively selected notes)
				}
			}
			(void) eof_get_selected_note_range(&start, &end, 1);	//Get the start and stop times of the note selection
			snprintf(dest_buffer, dest_buffer_size, "%.2f", (double)selected * 1000.0 / ((double)end - (double)start));
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//The fret hand position in effect at the pro guitar track's current seek position
	if(!ustricmp(macro, "PRO_GUITAR_TRACK_EFFECTIVE_FHP"))
	{
		if(tp)
		{	//If a pro guitar track is active
			unsigned long index = 0;

			if(eof_pro_guitar_track_find_effective_fret_hand_position_definition(tp, eof_note_type, EOF_SEEK_POS, &index, NULL, 0))
			{	//If a fret hand position is in effect
				unsigned long position, width;

				position = tp->handposition[index].end_pos;		//The fret hand position fret value
				width = eof_pro_guitar_find_fret_hand_position_width(tp, index);	//Determine the width of the fret hand position
				if(width)
				{	//If the width was determined
					snprintf(dest_buffer, dest_buffer_size, "%lu (w=%lu)", position, width);
				}
				return 1;
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//The tone in effect at the pro guitar track's current seek position
	if(!ustricmp(macro, "PRO_GUITAR_TRACK_EFFECTIVE_TONE"))
	{
		if(tp)
		{	//If a pro guitar track is active
			unsigned long tone;

			tone = eof_pro_guitar_track_find_effective_tone(tp, EOF_SEEK_POS);	//Find if there's a tone change in effect
			if(tone < EOF_MAX_PHRASES)
			{	//If a tone change is in effect
				snprintf(dest_buffer, dest_buffer_size, "%s", tp->tonechange[tone].name);
				return 1;
			}
			else
			{
				if(tp->defaulttone[0] != '\0')
				{	//If a default tone is defined for the track
					snprintf(dest_buffer, dest_buffer_size, "(%s)", tp->defaulttone);
					return 1;
				}
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//The defined start point
	if(!ustricmp(macro, "START_POINT"))
	{
		if(eof_song->tags->start_point != ULONG_MAX)
			eof_notes_panel_print_time(eof_song->tags->start_point, dest_buffer, panel->timeformat);	//Print in the current time format
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//The defined start point
	if(!ustricmp(macro, "END_POINT"))
	{
		if(eof_song->tags->end_point != ULONG_MAX)
			eof_notes_panel_print_time(eof_song->tags->end_point, dest_buffer, panel->timeformat);	//Print in the current time format
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//The name of the current input mode
	if(!ustricmp(macro, "INPUT_MODE_NAME"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_input_name[eof_input_mode]);

		return 1;
	}

	//The current playback speed
	if(!ustricmp(macro, "PLAYBACK_SPEED"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%d", eof_playback_speed / 10);

		return 1;
	}

	//The current grid snap setting
	if(!ustricmp(macro, "GRID_SNAP_SETTING"))
	{
		if(eof_snap_mode != EOF_SNAP_CUSTOM)
			snprintf(dest_buffer, dest_buffer_size, "%s", eof_snap_name[(int)eof_snap_mode]);
		else
		{
			if(eof_custom_snap_measure == 0)
				snprintf(dest_buffer, dest_buffer_size, "1/%d b", eof_snap_interval);
			else
				snprintf(dest_buffer, dest_buffer_size, "1/%d m", eof_snap_interval);
		}

		return 1;
	}

	//The selected fret catalog entry
	if(!ustricmp(macro, "SELECTED_CATALOG_ENTRY"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%lu of %lu", eof_song->catalog->entries ? eof_selected_catalog_entry + 1 : 0, eof_song->catalog->entries);
		return 1;
	}

	//The selected fret catalog entry's named
	if(!ustricmp(macro, "SELECTED_CATALOG_ENTRY_NAME"))
	{
		if((eof_selected_catalog_entry < eof_song->catalog->entries) && (eof_song->catalog->entry[eof_selected_catalog_entry].name[0] != '\0'))
		{	//If the active fret catalog has a defined name
			snprintf(dest_buffer, dest_buffer_size, "%s", eof_song->catalog->entry[eof_selected_catalog_entry].name);
			return 1;
		}

		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//The file name of the loaded chart audio
	if(!ustricmp(macro, "LOADED_OGG_NAME"))
	{
		if(!eof_silence_loaded)
			snprintf(dest_buffer, dest_buffer_size, "%s", get_filename(eof_loaded_ogg_name));
		else
			snprintf(dest_buffer, dest_buffer_size, "None");

		return 1;
	}

	//The strings that are currently affected by fret value shortcuts
	if(!ustricmp(macro, "FRET_VALUE_SHORTCUTS_SETTING"))
	{
		char shortcut_string[55] = {0};

		if(eof_get_pro_guitar_fret_shortcuts_string(shortcut_string))
		{	//If the note's fingering can be represented in string format
			snprintf(dest_buffer, dest_buffer_size, "%s", shortcut_string);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Error)");
		}

		return 1;
	}

	//The status of modifier keys and the last keypress's scan and ASCII codes
	if(!ustricmp(macro, "KEY_INPUT_STATUS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "CTRL:%c ALT:%c SHIFT:%c CODE:%d ASCII:%d ('%c')", KEY_EITHER_CTRL ? '*' : ' ', KEY_EITHER_ALT ? '*' : ' ', KEY_EITHER_SHIFT ? '*' : ' ', eof_last_key_code, eof_last_key_char, eof_last_key_char);
//		snprintf(dest_buffer, dest_buffer_size, "CTRL:%c ALT:%c SHIFT:%c,%c (%c) CODE:%d ASCII:%d ('%c')", KEY_EITHER_CTRL ? '*' : ' ', KEY_EITHER_ALT ? '*' : ' ', key[KEY_LSHIFT] ? '*' : ' ', key[KEY_RSHIFT] ? '*' : ' ', key_shifts & KB_SHIFT_FLAG ? '*' : ' ', eof_last_key_code, eof_last_key_char, eof_last_key_char);	//Debugging
		return 1;
	}

	//The current minimum note distance setting
	if(!ustricmp(macro, "NOTE_GAP"))
	{
		if(!eof_min_note_distance_intervals)
			snprintf(dest_buffer, dest_buffer_size, "%u ms", eof_min_note_distance);
		else if(eof_min_note_distance_intervals == 1)
			snprintf(dest_buffer, dest_buffer_size, "1/%u measure", eof_min_note_distance);
		else
			snprintf(dest_buffer, dest_buffer_size, "1/%u beat", eof_min_note_distance);
		return 1;
	}

	//The current program window height
	if(!ustricmp(macro, "WINDOW_HEIGHT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%lu", eof_screen_height);
		return 1;
	}

	//The current program window width
	if(!ustricmp(macro, "WINDOW_WIDTH"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%lu", eof_screen_width);
		return 1;
	}

	//The relative file name of the panel's text file
	if(!ustricmp(macro, "TEXT_FILE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", get_filename(panel->filename));
		return 1;
	}

	//The active difficulty number
	if(!ustricmp(macro, "ACTIVE_DIFFICULTY_NUMBER"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%u", eof_note_type);
		return 1;
	}

	//The active difficulty name
	if(!ustricmp(macro, "ACTIVE_DIFFICULTY_NAME"))
	{
		if(eof_note_type < 5)
		{	//If one of the named difficulties is active
			snprintf(dest_buffer, dest_buffer_size, "%s", &eof_note_type_name[eof_note_type][1]);	//Skip the leading space in the difficulty name string (used to mark difficulty populated status)
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Unnamed)");
		}
		return 1;
	}

	//The current 3D maximum depth
	if(!ustricmp(macro, "3D_MAX_DEPTH"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%d", eof_3d_max_depth);
		return 1;
	}

	//The current mouse x coordinate
	if(!ustricmp(macro, "MOUSE_X"))
	{
		char name[20] = {0};
		EOF_WINDOW *ptr = eof_coordinates_identify_window(mouse_x, mouse_y, name);	//Determine which subwindow the mouse is in
		if(ptr)
		{	//If it is in a subwindow
			snprintf(dest_buffer, dest_buffer_size, "%d (%s: %d)", mouse_x, name, mouse_x - ptr->x);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "%d", mouse_x);
		}
		return 1;
	}

	//The current mouse y coordinate
	if(!ustricmp(macro, "MOUSE_Y"))
	{
		char name[20] = {0};
		EOF_WINDOW *ptr = eof_coordinates_identify_window(mouse_x, mouse_y, name);	//Determine which subwindow the mouse is in
		if(ptr)
		{	//If it is in a subwindow
			snprintf(dest_buffer, dest_buffer_size, "%d (%s: %d)", mouse_y, name, mouse_y - ptr->y);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "%d", mouse_y);
		}
		return 1;
	}

	//The currently hovered over lane
	if(!ustricmp(macro, "EOF_HOVER_PIECE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%d", eof_hover_piece);
		return 1;
	}

	//The last calculated framerate
	if(!ustricmp(macro, "EOF_FPS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%.2f", eof_main_loop_fps);
		return 1;
	}

	//The status of the phase cancellation option
	if(!ustricmp(macro, "PHASE_CANCELLATION"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", (eof_phase_cancellation ? "On" : "Off"));
		return 1;
	}

	//The status of the center isolation option
	if(!ustricmp(macro, "CENTER_ISOLATION"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", (eof_center_isolation ? "On" : "Off"));
		return 1;
	}

	//The active zoom level
	if(!ustricmp(macro, "ZOOM_LEVEL"))
	{
		snprintf(dest_buffer, dest_buffer_size, "1/%d", eof_zoom);
		return 1;
	}

	//Active MIDI tones
	if(!ustricmp(macro, "ACTIVE_MIDI_TONES"))
	{
		unsigned channel;
		char temp[20];
		dest_buffer[0] = '\0';	//Empty this string
		for(channel = 0; channel < 6; channel++)
		{	//For each of the six MIDI channels EOF uses to play tones
			if(!eof_midi_channel_status[channel].on)
			{
				strncat(dest_buffer, "x ", dest_buffer_size - strlen(dest_buffer) - 1);	//Append the tone information
			}
			else
			{
				clock_t timeleft = ((eof_midi_channel_status[channel].stop_time - clock()) * 1000) / CLOCKS_PER_SEC;
				snprintf(temp, sizeof(temp) - 1, "%u (%ldms) ", eof_midi_channel_status[channel].note, timeleft);
				strncat(dest_buffer, temp, dest_buffer_size - strlen(dest_buffer) - 1);	//Append the tone information
			}
		}
		return 1;
	}

	if(!ustricmp(macro, "IR_ALBUM_ART_FILENAME"))
	{
		album_art_filename[0] = '\0';	//Empth this string
		if(eof_check_for_immerrock_album_art(eof_song_path, album_art_filename, sizeof(album_art_filename) - 1, NULL, 0))
		{	//If the project folder has any suitably named album art for use with IMMERROCK
			snprintf(dest_buffer, dest_buffer_size, "%s", get_filename(album_art_filename));
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Album art not found)");
		}
		return 1;
	}

	if(!ustricmp(macro, "LEFT_CLICK_X_COORD"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%d", eof_click_x);

		return 1;
	}

	if(!ustricmp(macro, "LEFT_CLICK_Y_COORD"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%d", eof_click_y);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_BEAT_SUBCEEDING_TEMPO"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_tempo_subceeding_number);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_BEAT_EXCEEDING_TEMPO"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_tempo_exceeding_number);

		return 1;
	}

	if(!ustricmp(macro, "IR_TRACK_EFFECTIVE_HAND_MODE"))
	{
		if(tp)
		{	//If a pro guitar track is active
			snprintf(dest_buffer, dest_buffer_size, "%s", eof_pro_guitar_track_find_effective_hand_mode_change(tp, EOF_SEEK_POS, NULL, NULL) ? "String" : "Chord");
		}

		return 1;
	}

	if(!ustricmp(macro, "IR_COMMENTS_DEFINED_STRING"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_ir_comments_defined);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_INVALID_DRUM_CHORD_WARNING"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_invalid_drum_chord_warning);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_INVALID_DRUM_CHORD"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_invalid_drum_chord);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_DRUM_FILL_MISSING_END_NOTE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_drum_fill_missing_end_note);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_CODA_ERROR"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_coda_error);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_CODA_ERROR_REASON"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_coda_error_reason);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_CODA"))
	{
		unsigned long coda_pos;	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

		coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);
		eof_notes_panel_print_time(coda_pos, dest_buffer, panel->timeformat);	//Print in the current time format

		return 1;
	}

	if(!ustricmp(macro, "FIRST_BRE_ERROR"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_bre_error);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_BRE_ERROR_REASON"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_bre_error_reason);

		return 1;
	}

	if(!ustricmp(macro, "TRACK_FIRST_BRE"))
	{
		unsigned long notepos;
		unsigned long coda_pos;	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

		coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);
		for(ctr2 = 0; ctr2 < eof_get_track_size(eof_song, eof_selected_track); ctr2++)
		{	//For each note in the active track track
			if(eof_get_note_type(eof_song, eof_selected_track, ctr2) != EOF_NOTE_SPECIAL)
				continue;	//If this isn't a note in the BRE tab, skip it

			if(coda_pos != ULONG_MAX)
			{	//If a [coda] event was defined
				notepos = eof_get_note_pos(eof_song, eof_selected_track, ctr2);
				if(notepos >= coda_pos)
				{	//If a BRE marker is defined at/after the [coda] event
					snprintf(dest_buffer, dest_buffer_size, "%lums - %lums", notepos, notepos + eof_get_note_length(eof_song, eof_selected_track, ctr2));

					return 1;
				}
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");

		return 1;
	}


	///DEBUGGING MACROS
	//The selected beat's PPQN value (used to calculate its BPM)
	if(!ustricmp(macro, "DEBUG_BEAT_PPQN"))
	{
		if(eof_selected_beat < eof_song->beats)
		{
			snprintf(dest_buffer, dest_buffer_size, "%lu", eof_song->beat[eof_selected_beat]->ppqn);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Error)");
		}
		return 1;
	}

	//The selected beat's length based on its PPQN value and time signature
	if(!ustricmp(macro, "DEBUG_BEAT_TEMPO_LENGTH"))
	{
		if(eof_selected_beat < eof_song->beats)
		{
			unsigned num = 4, den = 4;
			double length = (double)eof_song->beat[eof_selected_beat]->ppqn / 1000.0;	//Calculate the length of the beat from its tempo (this is the formula "beat_length = 60000 / BPM", where BPM = 60000000 / ppqn)

			(void) eof_get_effective_ts(eof_song, &num, &den, eof_selected_beat, 0);	//Get the time signature in effect at the selected beat
			if(eof_song->tags->accurate_ts && (den != 4))
			{	//If the user enabled the accurate time signatures song property, and the time signature necessitates adjustment (isn't #/4)
				length *= 4.0 / (double)den;	//Adjust for the time signature
			}
			snprintf(dest_buffer, dest_buffer_size, "%f", length);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Error)");
		}
		return 1;
	}

	//The selected beat's length based on its relative position to the next beat
	if(!ustricmp(macro, "DEBUG_BEAT_POS_LENGTH"))
	{
		if(eof_selected_beat + 1 < eof_song->beats)
		{
			double length = eof_song->beat[eof_selected_beat + 1]->fpos - eof_song->beat[eof_selected_beat]->fpos;
			snprintf(dest_buffer, dest_buffer_size, "%f", length);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Error)");
		}
		return 1;
	}

	//The selected beat's expected position based on the previous beat's tempo
	if(!ustricmp(macro, "DEBUG_BEAT_POS_FROM_PREV_BEAT_TEMPO"))
	{
		if(eof_selected_beat < eof_song->beats)
		{
			double length = eof_calculate_beat_pos_by_prev_beat_tempo(eof_song, eof_selected_beat);

			snprintf(dest_buffer, dest_buffer_size, "%f", length);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "(Error)");
		}
		return 1;
	}

	if(!ustricmp(macro, "DEBUG_eof_lclick_released"))
	{
		snprintf(dest_buffer, dest_buffer_size, "eof_lclick_released is %d", eof_lclick_released);
		return 1;
	}

	if(!ustricmp(macro, "DEBUG_eof_blclick_released"))
	{
		snprintf(dest_buffer, dest_buffer_size, "eof_blclick_released is %d", eof_blclick_released);
		return 1;
	}

	if(!ustricmp(macro, "DEBUG_eof_rclick_released"))
	{
		snprintf(dest_buffer, dest_buffer_size, "eof_rclick_released is %d", eof_rclick_released);
		return 1;
	}

	if(!ustricmp(macro, "DEBUG_mouse_b"))
	{
		snprintf(dest_buffer, dest_buffer_size, "mouse_b is %x", mouse_b);
		return 1;
	}

	if(!ustricmp(macro, "MOUSE_AREA"))
	{
		dest_buffer[0] = '\0';
		if(eof_mouse_area == 1)
			snprintf(dest_buffer, dest_buffer_size, "Difficulty tabs (%d, %d) - (%d, %d)", eof_difficulty_tab_boundary_x1, eof_difficulty_tab_boundary_y1, eof_difficulty_tab_boundary_x2, eof_difficulty_tab_boundary_y2);
		else if(eof_mouse_area == 2)
			snprintf(dest_buffer, dest_buffer_size, "Beat markers (%d, %d) - (%d, %d)", eof_beat_marker_boundary_x1, eof_beat_marker_boundary_y1, eof_beat_marker_boundary_x2, eof_beat_marker_boundary_y2);
		else if(eof_mouse_area == 3)
			snprintf(dest_buffer, dest_buffer_size, "Fretboard (%d, %d) - (%d, %d)", eof_fretboard_boundary_x1, eof_fretboard_boundary_y1, eof_fretboard_boundary_x2, eof_fretboard_boundary_y2);
		else if(eof_mouse_area == 4)
			snprintf(dest_buffer, dest_buffer_size, "Mini keyboard (%d, %d) - (%d, %d)", eof_mini_keyboard_boundary_x1, eof_mini_keyboard_boundary_y1, eof_mini_keyboard_boundary_x2, eof_mini_keyboard_boundary_y2);
		else if(eof_mouse_area == 5)
			snprintf(dest_buffer, dest_buffer_size, "Scroll bar (%d, %d) - (%d, %d)", 0, eof_scroll_bar_boundary_y1, eof_window_editor->w - 1, eof_scroll_bar_boundary_y2);
		else
			snprintf(dest_buffer, dest_buffer_size, "(Undefined)");

		return 1;
	}

	if(!ustricmp(macro, "MOUSE_CONSTRAINT"))
	{
		dest_buffer[0] = '\0';
		if(eof_mouse_bound)
		{	//If the mouse coordinates are constrained
			snprintf(dest_buffer, dest_buffer_size, "(%d, %d) - (%d, %d)", eof_mouse_boundary_x1, eof_mouse_boundary_y1, eof_mouse_boundary_x2, eof_mouse_boundary_y2);
		}

		return 1;
	}

	if(!ustricmp(macro, "DIFFICULTY_TAB_AREA"))
	{
		snprintf(dest_buffer, dest_buffer_size, "(%d, %d) - (%d, %d)", eof_difficulty_tab_boundary_x1, eof_difficulty_tab_boundary_y1, eof_difficulty_tab_boundary_x2, eof_difficulty_tab_boundary_y2);

		return 1;
	}

	if(!ustricmp(macro, "TOP_OF_2D_PANEL_SHOWS"))
	{
		if(eof_2d_render_top_option == 5)
			snprintf(dest_buffer, dest_buffer_size, "Note names");
		else if(eof_2d_render_top_option == 6)
			snprintf(dest_buffer, dest_buffer_size, "Section names");
		else if(eof_2d_render_top_option == 7)
			snprintf(dest_buffer, dest_buffer_size, "Fret hand positions");
		else if(eof_2d_render_top_option == 8)
			snprintf(dest_buffer, dest_buffer_size, "RS section names");
		else if(eof_2d_render_top_option == 9)
			snprintf(dest_buffer, dest_buffer_size, "RS sections and phrases");
		else if(eof_2d_render_top_option == 10)
			snprintf(dest_buffer, dest_buffer_size, "Tone changes");

		return 1;
	}
	///END OF DEBUGGING MACROS

	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_conditional_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long tracknum, tracksize, ctr, ctr2, ctr3, notectr, lead = 0, rhythm = 0, bass = 0, diff, count = 0;
	char album_art_filename[1024], name_buffer[101];
	char *count_string, *name_string;
	EOF_PRO_GUITAR_TRACK *tp = NULL;
	char time_string[15] = {0};
	EOF_LYRIC *lyricptr;
	EOF_PHRASE_SECTION *lineptr;
	char voxtracknames[4][10] = {"VOCALS: ", "HARM1: ", "HARM2: ", "HARM3: "};	//The vocal set to cite for lyric problems
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	///CONDITIONAL ROCKSMITH MACROS
	if(strcasestr_spec(macro, "_RS"))
	{	//If this macro contains "_RS"
		return eof_expand_notes_window_conditional_rs_macro(macro, dest_buffer, dest_buffer_size, panel);	//Let the Rocksmith conditional macro processing function handle it
	}

	///CONDITIONAL TRACK MACROS
	if(strcasestr_spec(macro, "_TRACK"))
	{	//If this macro contains "_TRACK"
		return eof_expand_notes_window_conditional_track_macro(macro, dest_buffer, dest_buffer_size, panel);	//Let the track conditional macro processing function handle it
	}

	if(eof_selected_beat >= eof_song->beats)
		eof_selected_beat = 0;	//If eof_selected_beat had become invalid, select the first beat
	tracknum = eof_song->track[eof_selected_track]->tracknum;
	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	if(eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		tp = eof_song->pro_guitar_track[tracknum];	//If the active track is a pro guitar track, cache the pointer to the track data

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing conditional Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	//A beat marker is hovered over by the mouse
	if(!ustricmp(macro, "IF_HOVER_BEAT"))
	{
		if(eof_beat_num_valid(eof_song, eof_hover_beat))
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The selected beat marker has a time signature in effect
	if(!ustricmp(macro, "IF_SELECTED_BEAT_HAS_TS"))
	{
		if(eof_song->beat[eof_selected_beat]->has_ts)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The seek position is within the scope of a beat
	if(!ustricmp(macro, "IF_SEEK_POS_BEAT"))
	{
		unsigned long beatnum = eof_get_beat(eof_song, EOF_SEEK_POS);

		if(beatnum < eof_song->beats)
		{	//The seek position is between the first and last beats
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The seek position is within the scope of a beat that has a time signature in effect
	if(!ustricmp(macro, "IF_SEEK_POS_BEAT_HAS_TS"))
	{
		unsigned long beatnum = eof_get_beat(eof_song, EOF_SEEK_POS);

		if(beatnum < eof_song->beats)
		{	//The seek position is between the first and last beats
			if(eof_song->beat[beatnum]->has_ts)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//A pro guitar track is active and tech view is in effect
	if(!ustricmp(macro, "IF_IS_TECH_VIEW"))
	{
		if(tp)
		{
			if(eof_menu_pro_guitar_track_get_tech_view_state(tp))
			{	//If tech view is in effect
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//A specific note/lyric is selected via mouse click
	if(!ustricmp(macro, "IF_NOTE_IS_SELECTED"))
	{
		if(eof_selection.current < tracksize)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//One or more notes are selected
	if(!ustricmp(macro, "IF_SELECTED_NOTES"))
	{
		if(eof_count_selected_and_unselected_notes(NULL))
		{	//If at least one note is selected
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A note is hovered over by the mouse
	if(!ustricmp(macro, "IF_HOVER_NOTE"))
	{
		if(eof_hover_note >= 0)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//Feedback input mode is in effect, and the seek position is at a note
	if(!ustricmp(macro, "IF_SEEK_HOVER_NOTE"))
	{
		if(eof_seek_hover_note >= 0)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A note/lyric is selected and was manually named
	if(!ustricmp(macro, "IF_SELECTED_NOTE_IS_NAMED"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			char *name = eof_get_note_name(eof_song, eof_selected_track, eof_selection.current);

			if(name[0] != '\0')
			{	//If this note was manually given a name
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//A pro guitar chord is selected and its has at least one chord name lookup match
	if(!ustricmp(macro, "IF_CAN_LOOKUP_SELECTED_CHORD_NAME"))
	{
		if(eof_selection.current < tracksize)
		{	//If a note is selected
			if(tp)
			{	//If a pro guitar track is active
				if(eof_count_chord_lookup_matches(tp, eof_selected_track, eof_selection.current))
				{	//If there's at least one chord lookup match
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	//If this track's tuning is not being reflected in chord name lookups
	if(!ustricmp(macro, "IF_TUNING_IGNORED"))
	{
		if(tp)
		{	//If a pro guitar track is active
			if(tp->ignore_tuning)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//If sound effects are disabled in preferences
	if(!ustricmp(macro, "IF_SOUND_CUES_DISABLED"))
	{
		if(eof_disable_sound_processing)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the start point is defined
	if(!ustricmp(macro, "IF_START_POINT_DEFINED"))
	{
		if(eof_song->tags->start_point != ULONG_MAX)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the end point is defined
	if(!ustricmp(macro, "IF_END_POINT_DEFINED"))
	{
		if(eof_song->tags->end_point != ULONG_MAX)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the selected fret catalog entry is named
	if(!ustricmp(macro, "IF_SELECTED_CATALOG_ENTRY_NAMED"))
	{
		if((eof_selected_catalog_entry < eof_song->catalog->entries) && (eof_song->catalog->entry[eof_selected_catalog_entry].name[0] != '\0'))
		{	//If the active fret catalog has a defined name
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the program window height is 480
	if(!ustricmp(macro, "IF_WINDOW_HEIGHT_IS_480"))
	{
		if(eof_screen_height == 480)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the program window height is 600
	if(!ustricmp(macro, "IF_WINDOW_HEIGHT_IS_600"))
	{
		if(eof_screen_height == 600)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the program window height is 768
	if(!ustricmp(macro, "IF_WINDOW_HEIGHT_IS_768"))
	{
		if(eof_screen_height == 768)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active difficulty level is a specific number
	count_string = strcasestr_spec(macro, "IF_ACTIVE_DIFFICULTY_IS_NUMBER_");	//Get a pointer to the text that would be the difficulty number
	if(count_string)
	{	//If the macro is this string
		if(eof_read_macro_number(count_string, &diff))
		{	//If the difficulty number was successfully parsed
			if(eof_note_type == diff)
			{	//If the number is the active difficulty number
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//If the active difficulty is Easy (Rock Band difficulty labeling)
	if(!ustricmp(macro, "IF_ACTIVE_DIFFICULTY_IS_EASY"))
	{
		if(eof_note_type == 0)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active difficulty is Medium (Rock Band difficulty labeling)
	if(!ustricmp(macro, "IF_ACTIVE_DIFFICULTY_IS_MEDIUM"))
	{
		if(eof_note_type == 1)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active difficulty is Hard (Rock Band difficulty labeling)
	if(!ustricmp(macro, "IF_ACTIVE_DIFFICULTY_IS_HARD"))
	{
		if(eof_note_type == 2)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active difficulty is Expert (Rock Band difficulty labeling)
	if(!ustricmp(macro, "IF_ACTIVE_DIFFICULTY_IS_EXPERT"))
	{
		if(eof_note_type == 3)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active difficulty has a solo section without any notes
	if(!ustricmp(macro, "IF_ACTIVE_DIFFICULTY_HAS_EMPTY_SOLO"))
	{
		unsigned long numsolos, soloctr, notepos, solonotes;
		long nextnote;
		EOF_PHRASE_SECTION *soloptr;

		//Start by examining the first note in the active track difficulty
		for(notectr = 0; notectr < tracksize; notectr++)
		{
			if(eof_get_note_type(eof_song, eof_selected_track, notectr) == eof_note_type)
				break;
		}

		numsolos = eof_get_num_solos(eof_song, eof_selected_track);
		for(soloctr = 0; soloctr < numsolos; soloctr++)
		{	//For each solo section in the active track
			solonotes = 0;	//Reset this counter
			soloptr = eof_get_solo(eof_song, eof_selected_track, soloctr);
			if(soloptr)
			{	//If the solo was properly found
				if(notectr >= tracksize)
				{	//If there are no more notes in the active track difficulty, this solo is empty
					dest_buffer[0] = '\0';
					return 3;	//True
				}

				notepos = eof_get_note_pos(eof_song, eof_selected_track, notectr);
				while(notepos <= soloptr->end_pos)
				{	//For all notes at/before the end of this solo
					if(notepos >= soloptr->start_pos)
					{	//If the note is within the scope of this solo, this solo isn't empty
						solonotes++;
						break;	//Exit while loop to examine next solo
					}
					nextnote = eof_track_fixup_next_note(eof_song, eof_selected_track, notectr);
					if(nextnote < 0)
					{	//If there is no next note in the active difficulty
						notectr = ULONG_MAX;	//Set a condition to indicate all notes were exhausted
						break;
					}
					notectr = nextnote;
					notepos = eof_get_note_pos(eof_song, eof_selected_track, notectr);
				}
				if(!solonotes)
				{	//If there were no notes in this solo
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		//No solos were found to be empty
		return 2;	//False
	}

	//If the active difficulty has no cymbal notes
	if(!ustricmp(macro, "IF_ACTIVE_DIFFICULTY_HAS_NO_CYMBALS"))
	{
		unsigned long i;

		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//If this is a drum track
			for(i = 0; i < tracksize; i++)
			{	//For each note in the track
				if(eof_get_note_type(eof_song, eof_selected_track, i) == eof_note_type)
				{	//If the note is in the active difficulty
					if(eof_note_is_cymbal(eof_song, eof_selected_track, i))
					{	//If this note contains a yellow, blue or green cymbal
						return 2;	//False
					}
				}
			}
		}

		//No cymbals were found
		dest_buffer[0] = '\0';
		return 3;	//True
	}

	//If the active track has any solos with less than 1 second of space between them
	if(!ustricmp(macro, "IF_ANY_SOLOS_CLOSER_THAN_1_SECOND"))
	{
		unsigned long numsolos, soloctr;
		EOF_PHRASE_SECTION *solo1, *solo2;
		int too_close = 0;

		numsolos = eof_get_num_solos(eof_song, eof_selected_track);
		if(numsolos < 2)
			return 2;	//False

		for(soloctr = 0; soloctr + 1 < numsolos; soloctr++)
		{	//For each solo section in the active track, up until the penultimate one
			solo1 = eof_get_solo(eof_song, eof_selected_track, soloctr);
			solo2 = eof_get_solo(eof_song, eof_selected_track, soloctr + 1);
			if(solo1 && solo2)
			{	//If this solo and the next solo were identified
				if((solo1->end_pos < solo2->start_pos) && (solo1->end_pos + 1000 > solo2->start_pos))
				{	//If the first solo ends before the second, but less than one second away
					too_close = 1;
				}
				else if((solo2->end_pos < solo1->start_pos) && (solo2->end_pos + 1000 > solo1->start_pos))
				{	//If the second solo ends before the first, but less than one second away
					too_close = 1;
				}
				if(too_close)
				{
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_NONZERO_MIDI_DELAY"))
	{
		if(eof_song->beat[0]->pos != 0)
		{	//If the first beat marker is at any timestamp other than 0ms
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_NO_LOADING_TEXT"))
	{
		if(!eof_check_string(eof_song->tags->loading_text))
		{	//If there is no loading text defined or it is just space characters
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_NO_PREVIEW_START_TIME"))
	{
		unsigned long entrynum = 0;
		char *ptr, *temp;
		int nonzeroes = 0;

		ptr = eof_find_ini_setting_tag(eof_song, &entrynum, "preview_start_time");
		if(ptr)
		{	//If there is a preview_start_time INI entry
			for(temp = ptr; *temp == ' '; temp++);	//Skip past any leading whitespace in the value portion of the INI setting
			//Manually check if the string is just zeroes, because strtoul() returns zero on error and also zero if the converted number is zero
			for(ctr = 0; temp[ctr] != '\0'; ctr++)
			{	//For each character until the end of the string
				if(temp[ctr] != '0')
				{	//If it's a character other than zero
					nonzeroes = 1;	//Track this
				}
			}
			if(!nonzeroes)
			{	//If the only characters in the string were the digit zero, this counts as a preview start time
				return 2;	//False
			}
			if(strtoul(temp, NULL, 10))
			{	//If the string was converted to a number that wasn't zero, this counts as a preview start time
				return 2;	//False
			}
		}

		dest_buffer[0] = '\0';
		return 3;	//True
	}

	if(!ustricmp(macro, "IF_NOTE_GAP_IS_IN_MS"))
	{
		if(!eof_min_note_distance_intervals)
		{	//If the configured note gap is in milliseconds instead of a per beat/measure interval
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_GRID_SNAP_ENABLED"))
	{
		if(eof_snap_mode != EOF_SNAP_OFF)
		{	//If grid snap is enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_FLAT_DD_VIEW_ACTIVE"))
	{
		if(eof_flat_dd_view)
		{	//If the flat DD view feature is in effect
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_PROJECT_HAS_IR_ALBUM_ART"))
	{
		album_art_filename[0] = '\0';	//Empth this string
		if(eof_check_for_immerrock_album_art(eof_song_path, album_art_filename, sizeof(album_art_filename) - 1, NULL, 0))
		{	//If the project folder has any suitably named album art for use with IMMERROCK
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ANY_LYRICS_ARE_OUTSIDE_LINES"))
	{
		eof_notes_macro_lyric_outside_line[0] = '\0';	//Erase this string
		for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lyrics); ctr++)
		{	//For each lyric
			lyricptr = eof_song->vocal_track[0]->lyric[ctr];
			if(lyricptr->type == 3)
				continue;	//If this lyric is in HARM3, skip it (this harmony part is not supposed to define lyric lines)
			if(eof_rocksmith_focus && lyricptr->type)
				continue;	//If Rocksmith focus is enabled and this lyric is in a harmony track, ignore it
			if((lyricptr->note == EOF_LYRIC_PERCUSSION) || (eof_find_lyric_line(ctr) != NULL))
				continue;	//If this lyric is vocal percussion or is within a line, skip it

			diff = (lyricptr->type <= 3) ? lyricptr->type : 0;
			eof_notes_panel_print_time(lyricptr->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
			snprintf(eof_notes_macro_lyric_outside_line, sizeof(eof_notes_macro_lyric_outside_line) - 1, "%spos %s", voxtracknames[diff], time_string);	//Write a string identifying the offending note
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_SONG_TITLE_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->title))
		{	//If the song title string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ARTIST_NAME_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->artist))
		{	//If the artist name string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_CHART_AUTHOR_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->frettist))
		{	//If the charter name string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ALBUM_NAME_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->album))
		{	//If the album name string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_GENRE_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->genre))
		{	//If the genre string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_YEAR_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->year))
		{	//If the year string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ANY_LYRIC_LINES_ARE_DEFINED"))
	{
		if(eof_song &&  eof_song->vocal_track[0]->lines)
		{	//If at least one lyric line exists
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ANY_LYRICS_ARE_NON_ASCII"))
	{
		eof_notes_macro_lyric_with_non_ascii[0] = '\0';	//Erase this string
		for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lyrics); ctr++)
		{	//For each lyric
			lyricptr = eof_song->vocal_track[0]->lyric[ctr];
			if(eof_rocksmith_focus && lyricptr->type)
				continue;	//If Rocksmith focus is enabled and this lyric is in a harmony track, ignore it
			if((lyricptr->text[0] != '\0') && (eof_string_has_non_ascii(lyricptr->text)))
			{	//If any of the lyrics that contain text have non ASCII characters
				diff = (lyricptr->type <= 3) ? lyricptr->type : 0;
				eof_notes_panel_print_time(lyricptr->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
				snprintf(eof_notes_macro_lyric_with_non_ascii, sizeof(eof_notes_macro_lyric_with_non_ascii) - 1, "%s%s - pos %s", voxtracknames[diff], eof_song->track[EOF_TRACK_VOCALS]->name, time_string);	//Write a string identifying the offending note
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_IR_LEAD_ARRANGEMENT_DEFINED"))
	{
		if(eof_detect_immerrock_arrangements(&lead, &rhythm, &bass))
		{	//If the arrangement designations were determined
			if(lead)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_IR_RHYTHM_ARRANGEMENT_DEFINED"))
	{
		if(eof_detect_immerrock_arrangements(&lead, &rhythm, &bass))
		{	//If the arrangement designations were determined
			if(rhythm)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_IR_BASS_ARRANGEMENT_DEFINED"))
	{
		if(eof_detect_immerrock_arrangements(&lead, &rhythm, &bass))
		{	//If the arrangement designations were determined
			if(bass)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RB_SECTIONS_DEFINED"))
	{
		if(eof_count_rockband_sections())
		{	//If at least one section event is found
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	name_string = strcasestr_spec(macro, "IF_EVENT_DEFINED_");	//Get a pointer to the text that would be the event text
	if(name_string)
	{	//If the macro is this string
		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the phrase name was successfully parsed
			if(eof_song_contains_event(eof_song, name_string, 0, 0xFFFF, 0))
			{	//If the project has the text event
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_IR_SECTIONS_DEFINED"))
	{
		if(eof_count_immerrock_sections())
		{	//If at least one section event is found
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_SEEK_POS_IS_IN_RB_SECTION"))
	{
		unsigned long index = 0;

		if(eof_lookup_effective_rockband_section_at_pos(eof_song, EOF_SEEK_POS, eof_selected_track, 0, 0, &index))
		{	//if a section name was found to be in effect at the seek position
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_SEEK_POS_IS_IN_IR_SECTION"))
	{
		char section[50];

		if(eof_lookup_immerrock_effective_section_at_pos(eof_song, EOF_SEEK_POS, section, sizeof(section)))
		{	//If a section name was found to be in effect at the seek position
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_MIDI_EXPORT_ENABLED"))
	{
		if(eof_write_fof_files)
		{	//If the "Save FoF/CH/Phase Shift files" export preference is enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RB_EXPORT_ENABLED"))
	{
		if(eof_write_rb_files)
		{	//If the "Save separate Rock Band files" export preference is enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_IR_EXPORT_ENABLED"))
	{
		if(eof_write_immerrock_files)
		{	//If the "Save separate IMMERROCK files" export preference is enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_MIN_NOTE_DISTANCE_NOT_BEAT_OR_MEASURE_BASED"))
	{
		if(!eof_min_note_distance_intervals || !eof_min_note_distance)
		{	//If the minimum note distance is not in beat or measure intervals, or the interval number is zero
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_LEFT_MOUSE_BUTTON_HELD"))
	{
		if(!eof_lclick_released)
		{	//If the left button is not in a released state
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_MOUSE_CONSTRAINED"))
	{
		if(eof_mouse_bound)
		{	//If the mouse coordinates are constrained
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_SELECTED_BEAT_HAS_KEY_SIGNATURE"))
	{
		if(eof_song->beat[eof_selected_beat]->flags & EOF_BEAT_FLAG_KEY_SIG)
		{	//If the selected beat has a defined key signature
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_FRET_VALUE_SHORTCUTS_LIMITED"))
	{
		if(eof_pro_guitar_fret_bitmask != 63)
		{	//If the user has reduced the fret value shortcut bitmask from the default of all strings
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	count_string = strcasestr_spec(macro, "IF_ANY_TEMPO_SUBCEEDS_");	//Get a pointer to the text that would be the tempo (integer)
	if(count_string)
	{	//If the macro is this string
		unsigned long tempo;
		double thistempo;

		eof_notes_macro_tempo_subceeding_number[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &tempo))
		{	//If the tempo was successfully parsed
			for(ctr = 0; ctr < eof_song->beats; ctr++)
			{	//For each beat in the project
				thistempo = 60000000.0 / (double)eof_song->beat[ctr]->ppqn;
				if((unsigned long)(thistempo + DBL_EPSILON) < tempo)
				{	//Accounting for floating point precision limitations, if the tempo on this beat is lower than the target
					eof_notes_panel_print_time(eof_song->beat[ctr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_tempo_subceeding_number, sizeof(eof_notes_macro_tempo_subceeding_number) - 1, "Beat #%lu : pos %s : %.2fBPM", ctr, time_string, thistempo);	//Write a string identifying the offending beat
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	count_string = strcasestr_spec(macro, "IF_ANY_TEMPO_EXCEEDS_");	//Get a pointer to the text that would be the tempo (integer)
	if(count_string)
	{	//If the macro is this string
		unsigned long tempo;
		double thistempo;

		eof_notes_macro_tempo_exceeding_number[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &tempo))
		{	//If the tempo was successfully parsed
			for(ctr = 0; ctr < eof_song->beats; ctr++)
			{	//For each beat in the project
				thistempo = 60000000.0 / (double)eof_song->beat[ctr]->ppqn;
				if((unsigned long)(thistempo + DBL_EPSILON) > tempo)
				{	//Accounting for floating point precision limitations, if the tempo on this beat is greater than the target
					eof_notes_panel_print_time(eof_song->beat[ctr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_tempo_exceeding_number, sizeof(eof_notes_macro_tempo_exceeding_number) - 1, "Beat #%lu : pos %s : %.2fBPM", ctr, time_string, thistempo);	//Write a string identifying the offending beat
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ANY_LYRICS_EXTEND_OUTSIDE_LINES"))
	{
		eof_notes_macro_lyric_extending_outside_line[0] = '\0';	//Erase this string
		for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lyrics); ctr++)
		{	//For each lyric
			lyricptr = eof_song->vocal_track[0]->lyric[ctr];	//Simplify
			if(eof_rocksmith_focus && lyricptr->type)
				continue;	//If Rocksmith focus is enabled and this lyric is in a harmony track, ignore it
			if(lyricptr->note != EOF_LYRIC_PERCUSSION)
			{	//If this is not a vocal percussion note
				lineptr = eof_find_lyric_line(ctr);
				if(lineptr)
				{	//If this lyric begins within a lyric line
					if(lyricptr->pos + lyricptr->length > lineptr->end_pos)
					{	//If this lyric extends beyond the end of the lyric line it begins in
						diff = (lyricptr->type <= 3) ? lyricptr->type : 0;
						eof_notes_panel_print_time(lyricptr->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_lyric_extending_outside_line, sizeof(eof_notes_macro_lyric_extending_outside_line) - 1, "%spos %s : \"%s\"", voxtracknames[diff], time_string, lyricptr->text);	//Write a string identifying the offending lyric
						dest_buffer[0] = '\0';
						return 3;	//True
					}
				}
			}
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_CHART_HAS_ANY_NOTES"))
	{
		if(eof_get_chart_size(eof_song))
		{	//If any of the project's tracks have at least one note/lyric
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TEMPO_MAP_LOCKED"))
	{
		if(eof_song->tags->tempo_map_locked)
		{	//If the tempo map is locked
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_CLICK_AND_DRAG_DISABLED"))
	{
		if(eof_song->tags->click_drag_disabled)
		{	//If click and drag is disabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A pro guitar track is active and fingering view is in effect
	if(!ustricmp(macro, "IF_IS_FINGERING_VIEW"))
	{
		if(tp)
		{
			if(eof_fingering_view)
			{	//If fingering view is in effect
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ANY_LYRIC_LINES_BEGIN_WITH_LOWERCASE"))
	{
		eof_notes_macro_lyric_line_beginning_with_lowercase[0] = '\0';	//Erase this string
		for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lines); ctr++)
		{	//For each lyric line
			lineptr = &eof_song->vocal_track[0]->line[ctr];
			if(eof_rocksmith_focus && lineptr->difficulty)
				continue;	//If Rocksmith focus is enabled and this lyric line is in a harmony track, ignore it
			for(ctr2 = 0; ctr2 < eof_song->vocal_track[0]->lyrics; ctr2++)
			{	//For each lyric
				lyricptr = eof_song->vocal_track[0]->lyric[ctr2];
				if(lyricptr->type != lineptr->difficulty)
					continue;	//If this lyric isn't in the same difficulty as the line being examined, skip it

				if((lyricptr->pos >= lineptr->start_pos) && (lyricptr->pos <= lineptr->end_pos))
				{	//If this is the first lyric found to be in the lyric line
					if(islower(lyricptr->text[0]))
					{	//If the first character in the lyric's text is a lowercase letter
						diff = (lyricptr->type <= 3) ? lyricptr->type : 0;
						eof_notes_panel_print_time(lyricptr->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_lyric_line_beginning_with_lowercase, sizeof(eof_notes_macro_lyric_line_beginning_with_lowercase) - 1, "%spos %s : \"%s\"", voxtracknames[diff], time_string, lyricptr->text);	//Write a string identifying the offending lyric
						dest_buffer[0] = '\0';
						return 3;	//True
					}
					break;	//Stop looking for lyrics in this line
				}
			}
		}
		return 2;	//False
	}

	count_string = strcasestr_spec(macro, "IF_ANY_LYRIC_LINE_EXCEEDS_LENGTH_");	//Get a pointer to the text that would be the line length
	if(count_string)
	{	//If the macro is this string
		unsigned long threshold_length, length;
		char needs_space;

		eof_notes_macro_lyric_line_exceeding_length[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &threshold_length))
		{	//If the length was successfully parsed
			for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lines); ctr++)
			{	//For each lyric line
				length = needs_space = 0;
				lineptr = &eof_song->vocal_track[0]->line[ctr];
				if(eof_rocksmith_focus && lineptr->difficulty)
					continue;	//If Rocksmith focus is enabled and this lyric line is in a harmony track, ignore it

				for(ctr2 = 0; ctr2 < eof_song->vocal_track[0]->lyrics; ctr2++)
				{	//For each lyric
					lyricptr = eof_song->vocal_track[0]->lyric[ctr2];
					if(lyricptr->type != lineptr->difficulty)
						continue;	//If this lyric isn't in the same vocal set as the line being examined, skip it
					if(lyricptr->pos > lineptr->end_pos)
						break;	//If this and all remaining lyrics are after the end of the lyric line, stop checking lyrics for this line

					if(lyricptr->pos >= lineptr->start_pos)
					{	//If this lyric is in the line
						if(needs_space)
						{	//If the previous lyric didn't end in a hyphen or equal sign, it is separated from this lyric with an implied space
							length++;
							needs_space = 0;	//Reset this condition
						}
						length += ustrlen(lyricptr->text);
						if(!ustrchr(lyricptr->text, '-') && !ustrchr(lyricptr->text, '='))
						{	//If this lyric contains neither a hyphen nor an equal sign
							needs_space = 1;	//The next lyric (if any) will automatically be separated from this one by a space
						}
						if(ustrchr(lyricptr->text, '-'))
						{	//If this lyric does contain a hyphen
							length--;		//It won't be written to the lyrics as it's for grouping only, don't count it in the lyric's length
						}
						if(length > threshold_length)
						{
							diff = (lyricptr->type <= 3) ? lyricptr->type : 0;
							eof_notes_panel_print_time(lyricptr->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_lyric_line_exceeding_length, sizeof(eof_notes_macro_lyric_line_exceeding_length) - 1, "%spos %s : \"...%s...\"", voxtracknames[diff], time_string, lyricptr->text);	//Write a string identifying the offending lyric at the point where the limit is exceeded
							dest_buffer[0] = '\0';
							return 3;	//True
						}
					}
				}
			}
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_SELECTED_LYRIC_HAS_PITCH"))
	{
		if(eof_vocals_selected && (eof_selection.track == EOF_TRACK_VOCALS) && (eof_selection.current < tracksize))
		{
			unsigned long note = eof_get_note_note(eof_song, eof_selected_track, eof_selection.current);
			if((note >= 36) && (note <= 84))
			{	//If the lyric has a defined pitch
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}
		return 2;	//False
	}

	name_string = strcasestr_spec(macro, "IF_ANY_LYRICS_CONTAIN_PUNCTUATION_EXCEPT_");	//Get a pointer to the text that would be the character list
	if(name_string)
	{	//If the macro is this string
		char approved, disqualified = 0;

		eof_notes_macro_lyric_line_contains_unwanted_punct[0] = '\0';	//Erase this string
		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the character list was successfully parsed
			for(ctr = 0; ctr < eof_song->vocal_track[0]->lyrics; ctr++)
			{	//For each lyric
				lyricptr = eof_song->vocal_track[0]->lyric[ctr];
				if(eof_rocksmith_focus && lyricptr->type)
					continue;	//If Rocksmith focus is enabled and this lyric is in a harmony track, ignore it
				for(ctr2 = 0; lyricptr->text[ctr2] != '\0'; ctr2++)
				{	//For each character in the lyric
					approved = 0;
					if(ispunct(lyricptr->text[ctr2]))
					{	//If this character is punctuation
						for(ctr3 = 0; name_buffer[ctr3] != '\0'; ctr3++)
						{	//For each character in the exemption string
							if(lyricptr->text[ctr2] == name_buffer[ctr3])
							{	//If the character in the lyric is in the exemption string
								approved = 1;
								break;	//Stop checking the exemption string
							}
						}
					}
					else
						approved = 1;

					if(!approved)
					{
						disqualified = 1;
						break;	//Stop checking the lyric
					}
				}

				if(disqualified)
				{
					diff = (lyricptr->type <= 3) ? lyricptr->type : 0;
					eof_notes_panel_print_time(lyricptr->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_lyric_line_contains_unwanted_punct, sizeof(eof_notes_macro_lyric_line_contains_unwanted_punct) - 1, "%spos %s : \"%s\"", voxtracknames[diff], time_string, lyricptr->text);	//Write a string identifying the offending lyric
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_HARM1_DEFINES_OVERDRIVE"))
	{
		eof_notes_macro_harm1_lyric_line_has_overdrive[0] = '\0';	//Erase this string
		for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lines); ctr++)
		{	//For each lyric line
			lineptr = &eof_song->vocal_track[0]->line[ctr];
			if((lineptr->difficulty == 1) && (lineptr->flags & EOF_LYRIC_LINE_FLAG_OVERDRIVE))
			{	//If this lyric line is in the HARM1 vocal set and has overdrive applied
				eof_notes_panel_print_time(lineptr->start_pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
				snprintf(eof_notes_macro_harm1_lyric_line_has_overdrive, sizeof(eof_notes_macro_harm1_lyric_line_has_overdrive) - 1, "%spos %s", voxtracknames[1], time_string);	//Write a string identifying the offending lyric line
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_HARM3_DEFINES_LYRIC_LINES"))
	{
		eof_notes_macro_harm3_lyric_line[0] = '\0';	//Erase this string
		for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lines); ctr++)
		{	//For each lyric line
			lineptr = &eof_song->vocal_track[0]->line[ctr];
			if(lineptr->difficulty == 3)
			{	//If this lyric line is in the HARM3 vocal set
				eof_notes_panel_print_time(lineptr->start_pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
				snprintf(eof_notes_macro_harm3_lyric_line, sizeof(eof_notes_macro_harm3_lyric_line) - 1, "%spos %s", voxtracknames[1], time_string);	//Write a string identifying the offending lyric line
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}
		return 2;	//False
	}

	count_string = strcasestr_spec(macro, "IF_PREV_VOCAL_SET_DOES_NOT_COVER_ALL_LYRICS_IN_SET_");	//Get a pointer to the text that would be the target vocal set number
	if(count_string)
	{	//If the macro is this string
		unsigned long target_diff;

		eof_notes_macro_lyric_not_covered_in_prev_vocal_set[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &target_diff) && (target_diff > 0) && (target_diff < 4))
		{	//If the target vocal set number was successfully parsed and it is a valid parameter (can only target harmony vocal sets)
			for(ctr = 0; eof_song && (ctr < eof_song->vocal_track[0]->lyrics); ctr++)
			{	//For each lyric
				lyricptr = eof_song->vocal_track[0]->lyric[ctr];	//Simplify
				if(lyricptr->type != target_diff)
					continue;	//If this lyric isn't in the specified vocal set, skip it

				for(ctr2 = 0; ctr2 < eof_song->vocal_track[0]->lines; ctr2++)
				{	//For each lyric line
					lineptr = &eof_song->vocal_track[0]->line[ctr2];	//Simplify

					if(lineptr->difficulty != target_diff - 1)
						continue;	//If this lyric line isn't in the vocal set number that is one lower than the target vocal set, skip it
					if((lyricptr->pos >= lineptr->start_pos) && (lyricptr->pos <= lineptr->end_pos))
						break;		//if this lyric is within the lower numbered vocal set's lyric line, break from loop
				}
				if(ctr2 >= eof_song->vocal_track[0]->lines)
				{	//If the lyric was not found to be within the span of an appropriate lyric line
					eof_notes_panel_print_time(lineptr->start_pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_lyric_not_covered_in_prev_vocal_set, sizeof(eof_notes_macro_lyric_not_covered_in_prev_vocal_set) - 1, "%spos %s : \"%s\"", voxtracknames[target_diff], time_string, lyricptr->text);	//Write a string identifying the offending lyric
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_AUDIO_IS_LOADED"))
	{
		if(!eof_silence_loaded)	//If an OGG file is loaded
		{
			dest_buffer[0] = '\0';
			return 3;		//True
		}

		return 2;	//False
	}

	//Song and track comments
	if(!ustricmp(macro, "IF_IR_COMMENTS_DEFINED"))
	{
		char *value, *arrstring;
		unsigned long index;

		eof_notes_macro_ir_comments_defined[0] = '\0';		//Erase this string
		if(eof_check_string(eof_song->tags->loading_text))
		{	//If the project has loading text defined
			eof_strncat(eof_notes_macro_ir_comments_defined, "Song", sizeof(eof_notes_macro_ir_comments_defined));
			count++;
		}
		value = eof_find_ini_setting_tag(eof_song, &index, "Comment_Lead");
		if(eof_check_string(value))
		{	//If the lead track comments are defined and isn't just whitespace
			if(count > 0)
				arrstring = ", Lead";	//If there were other arrangements written in this list already, prepend a comma
			else
				arrstring = "Lead";

			eof_strncat(eof_notes_macro_ir_comments_defined, arrstring, sizeof(eof_notes_macro_ir_comments_defined));
			count++;
		}
		value = eof_find_ini_setting_tag(eof_song, &index, "Comment_Rhythm");
		if(eof_check_string(value))
		{	//If the lead track comments are defined and isn't just whitespace
			if(count > 0)
				arrstring = ", Rhythm";	//If there were other arrangements written in this list already, prepend a comma
			else
				arrstring = "Rhythm";

			eof_strncat(eof_notes_macro_ir_comments_defined, arrstring, sizeof(eof_notes_macro_ir_comments_defined));
			count++;
		}
		value = eof_find_ini_setting_tag(eof_song, &index, "Comment_Bass");
		if(eof_check_string(value))
		{	//If the lead track comments are defined and isn't just whitespace
			if(count > 0)
				arrstring = ", Bass";	//If there were other arrangements written in this list already, prepend a comma
			else
				arrstring = "Bass";

			eof_strncat(eof_notes_macro_ir_comments_defined, arrstring, sizeof(eof_notes_macro_ir_comments_defined));
			count++;
		}

		if(count)
		{
			dest_buffer[0] = '\0';
			eof_strncat(eof_notes_macro_ir_comments_defined, " comments defined.", sizeof(eof_notes_macro_ir_comments_defined));
			return 3;	//True
		}

		return 2;	//False
	}

	//Dislike notes selected
	if(!ustricmp(macro, "IF_DISLIKE_NOTES_SELECTED"))
	{
		if(eof_selection.track == eof_selected_track)
		{	//If any existing note selection reflects the active track
			for(ctr = 0; ctr < tracksize; ctr++)
			{	//For each note in the active track
				if(eof_selection.multi[ctr] && (eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type))
				{	//If the note is selected and in the active track difficulty
					for(ctr2 = ctr + 1; ctr2 < tracksize; ctr2++)
					{	//For each remaining note in the active track
						if(eof_selection.multi[ctr2] && (eof_get_note_type(eof_song, eof_selected_track, ctr2) == eof_note_type))
						{	//If this remaining note is selected and in the active track difficulty
							if(eof_note_compare(eof_song, eof_selected_track, ctr, eof_selected_track, ctr2, 1) != 0)
							{	//If a thorough comparison of the notes find that they do not match
								return 3;	//True
							}
						}
					}
				}
			}
		}

		return 2;	//False
	}

	//Notes with dislike names selected
	if(!ustricmp(macro, "IF_DISLIKE_NOTE_NAMES_SELECTED"))
	{
		char *str1, *str2;

		if(eof_selection.track == eof_selected_track)
		{	//If any existing note selection reflects the active track
			for(ctr = 0; ctr < tracksize; ctr++)
			{	//For each note in the active track
				if(eof_selection.multi[ctr] && (eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type))
				{	//If the note is selected and in the active track difficulty
					str1 = eof_get_note_name(eof_song, eof_selected_track, ctr);
					if(eof_check_string(str1))
					{	//If the note has a defined name that isn't just white space
						for(ctr2 = ctr + 1; ctr2 < tracksize; ctr2++)
						{	//For each remaining note in the active track
							if(eof_selection.multi[ctr2] && (eof_get_note_type(eof_song, eof_selected_track, ctr2) == eof_note_type))
							{	//If this remaining note is selected and in the active track difficulty
								str2 = eof_get_note_name(eof_song, eof_selected_track, ctr2);
								if(eof_check_string(str2))
								{	//If this remaining note has a defined name that isn't just white space
									if(strcmp(str1, str2) != 0)
									{	//If the note names are not identical (case sensitive match)
										return 3;	//True
									}
								}
							}
						}
					}
				}
			}
		}

		return 2;	//False
	}

	//Drum fills without a note at the end position in each of the four standard difficulties
	if(!ustricmp(macro, "IF_ANY_DRUM_FILL_MISSING_END_NOTE"))
	{
		EOF_LEGACY_TRACK *dp;	//Drum track pointer
		unsigned long coda_pos;	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

		eof_notes_macro_drum_fill_missing_end_note[0] = '\0';		//Erase this string
		coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_drum(eof_song, ctr))
				continue;	//Skip non drum tracks

			dp = eof_song->legacy_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(ctr2 = 0; ctr2 < dp->notes; ctr2++)
			{	//For each note in this drum track
				char note_found[4];		//Tracks whether the applicable note was found for the current drum fill in each of the four difficulties
				unsigned long targetpos;	//The end position of the drum fill

				if(dp->note[ctr2]->pos >= coda_pos)
					break;		//If this and all remaining notes are at/after the [coda] event, they are not drum fill markers
				if(dp->note[ctr2]->type != EOF_NOTE_SPECIAL)
					continue;	//If this note isn't in the BRE tab, skip it

				targetpos = dp->note[ctr2]->pos + dp->note[ctr2]->length;
				note_found[0] = note_found[1] = note_found[2] = note_found[3] = 0;	//Reset the results
				for(ctr3 = 0; ctr3 < dp->notes; ctr3++)
				{	//For each note in this drum track
					if(dp->note[ctr3]->type > 3)
						continue;	//If this isn't a note in one of the first four difficulties, skip it
					if(dp->note[ctr3]->pos > targetpos)
						break;		//If this and all remaining notes begin after the drum fill, stop checking the notes

					if(dp->note[ctr3]->pos == targetpos)
					{	//If this note is at the end position of the drum fill
						note_found[dp->note[ctr3]->type] = 1;	//Track that the requisite note was found in this note's difficulty
					}
				}

				if(!note_found[0] || !note_found[1] || !note_found[2] || !note_found[3])
				{	//If the requisite note was not found in any of the difficulties
					eof_notes_panel_print_time(targetpos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_drum_fill_missing_end_note, sizeof(eof_notes_macro_drum_fill_missing_end_note) - 1, "%s - %s%s%s%s : pos %s", eof_song->track[ctr]->name, (!note_found[0] ? "E" : ""), (!note_found[1] ? "M" : ""), (!note_found[2] ? "H" : ""), (!note_found[3] ? "X" : ""), time_string);	//Write a string identifying the offending fill
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_CODA_EVENT_ERROR"))
	{
		eof_notes_macro_coda_error[0] = '\0';	//Erase these strings
		eof_notes_macro_coda_error_reason[0] = '\0';
		for(ctr = 0; ctr < eof_song->text_events; ctr++)
		{	//For each text event
			if(!ustricmp(eof_song->text_event[ctr]->text, "coda"))
			{	//If this is a coda event missing brackets
				snprintf(eof_notes_macro_coda_error_reason, sizeof(eof_notes_macro_coda_error_reason) - 1, "[coda] event is missing brackets:");
				eof_notes_panel_print_time(eof_get_text_event_pos(eof_song, ctr), time_string, panel->timeformat);	//Build the timestamp in the current time format
				snprintf(eof_notes_macro_coda_error, sizeof(eof_notes_macro_coda_error) - 1, "Pos %s", time_string);	//Write a string identifying the offending event
				dest_buffer[0] = '\0';
				return 3;	//True
			}

			if(!ustricmp(eof_song->text_event[ctr]->text, "[coda]"))
			{	//If this is a coda event
				for(ctr2 = 0; eof_song->text_event[ctr]->text[ctr2] != '\0'; ctr2++)
				{	//For each character in the event
					if(isupper(eof_song->text_event[ctr]->text[ctr2]))
					{	//If this is an uppercase letter
						snprintf(eof_notes_macro_coda_error_reason, sizeof(eof_notes_macro_coda_error_reason) - 1, "[coda] event has uppercase:");
						eof_notes_panel_print_time(eof_get_text_event_pos(eof_song, ctr), time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_coda_error, sizeof(eof_notes_macro_coda_error) - 1, "Pos %s", time_string);	//Write a string identifying the offending event
						dest_buffer[0] = '\0';
						return 3;	//True
					}
				}

				if(eof_song->text_event[ctr]->track != 0)
				{	//If this is a track-specific event
					snprintf(eof_notes_macro_coda_error_reason, sizeof(eof_notes_macro_coda_error_reason) - 1, "[coda] event is track-specific instead of global:");
					eof_notes_panel_print_time(eof_get_text_event_pos(eof_song, ctr), time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_coda_error, sizeof(eof_notes_macro_coda_error) - 1, "%s - Pos %s", eof_song->track[eof_song->text_event[ctr]->track]->name, time_string);	//Write a string identifying the offending event
					dest_buffer[0] = '\0';
					return 3;	//True
				}

				count++;	//Count how many valid [coda] events were found
				if(count > 1)
				{
					snprintf(eof_notes_macro_coda_error_reason, sizeof(eof_notes_macro_coda_error_reason) - 1, "More than one [coda] event is defined:");
					eof_notes_panel_print_time(eof_get_text_event_pos(eof_song, ctr), time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_coda_error, sizeof(eof_notes_macro_coda_error) - 1, "Pos %s", time_string);	//Write a string identifying the offending event
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}//If this is a coda event
		}//For each text event

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_CODA_DEFINED"))
	{
		if(eof_song_lookup_first_event(eof_song, "[coda]", 0, 0xFFFF, 0) != ULONG_MAX)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}


	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_conditional_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_conditional_rs_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long tracknum, ctr, ctr2, notectr, stringnum, bitmask, count = 0;
	int retval = 2;	//Consider this false unless an offending instance in the active track is found
	char name_buffer[101];
	char *count_string, *name_string;
	char restore_tech_view = 0;			//If tech view is in effect, it is temporarily disabled so that the correct note set can be examined
	EOF_PRO_GUITAR_TRACK *tp = NULL;
	EOF_RS_TECHNIQUES tech = {0};
	char time_string[15] = {0};
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	if(eof_selected_beat >= eof_song->beats)
		eof_selected_beat = 0;	//If eof_selected_beat had become invalid, select the first beat
	tracknum = eof_song->track[eof_selected_track]->tracknum;
	if(eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		tp = eof_song->pro_guitar_track[tracknum];	//If the active track is a pro guitar track, cache the pointer to the track data

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing conditional Rocksmith Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	if(!ustricmp(macro, "IF_RS_SECTIONS_DEFINED"))
	{
		for(ctr = 0; ctr < eof_song->beats; ctr++)
		{	//For each beat in the chart
			if(eof_song->beat[ctr]->contained_rs_section_event >= 0)
			{	//If this beat has a Rocksmith section
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_SEEK_POS_IS_IN_RS_SECTION"))
	{
		char section[50];

		if(eof_lookup_rocksmith_effective_section_at_pos(eof_song, EOF_SEEK_POS, section, sizeof(section)))
		{	//If a section name was found to be in effect at the seek position
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RS_EXPORT_ENABLED"))
	{
		if(eof_write_rs_files || eof_write_rs2_files)
		{	//If either the "Save separate Rocksmith 1 files" or "Save separate Rocksmith 2 files" export preferences are enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RS1_EXPORT_ENABLED"))
	{
		if(eof_write_rs_files)
		{	//If the "Save separate Rocksmith 1 files" export preference is enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RS2_EXPORT_ENABLED"))
	{
		if(eof_write_rs2_files)
		{	//If the "Save separate Rocksmith 2 files" export preference is enabled
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//Test this before "IF_RS_PHRASE_DEFINED_", because the latter is a substring and would be matched
	name_string = strcasestr_spec(macro, "IF_RS_PHRASE_DEFINED_MULTIPLE_TIMES_");	//Get a pointer to the text that would be the phrase name
	if(name_string)
	{	//If the macro is this string
		char match = 0;
		unsigned long lastmatchpos = 0, thismatchpos;

		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the phrase name was successfully parsed
			for(ctr = 0; ctr < eof_song->text_events; ctr++)
			{	//For each event in the project
				if(!eof_song->text_event[ctr]->track || (eof_song->text_event[ctr]->track == eof_selected_track))
				{	//If the event applies to either all tracks or the active track
					if(eof_song->text_event[ctr]->flags & EOF_EVENT_FLAG_RS_PHRASE)
					{	//If the event is a Rocksmith phrase
						if(!ustrcmp(eof_song->text_event[ctr]->text, name_buffer))
						{	//If the event text matches the text in the macro
							thismatchpos = eof_get_text_event_pos(eof_song, ctr);	//Get the position of this event in milliseconds
							if(match)
							{	//If this isn't the first matching event
								if(lastmatchpos != thismatchpos)
								{	//If the previous match was at a different timestamp
									dest_buffer[0] = '\0';
									return 3;	//True
								}
							}
							match = 1;
							lastmatchpos = thismatchpos;
						}
					}
				}
			}
		}

		return 2;	//False
	}

	name_string = strcasestr_spec(macro, "IF_RS_PHRASE_DEFINED_");	//Get a pointer to the text that would be the phrase name
	if(name_string)
	{	//If the macro is this string
		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the phrase name was successfully parsed
			if(eof_song_contains_event(eof_song, name_buffer, eof_selected_track, EOF_EVENT_FLAG_RS_PHRASE, 2))
			{	//If the phrase is defined in an event specific to the active track or to the entire project
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	name_string = strcasestr_spec(macro, "IF_RS_SECTION_DEFINED_");	//Get a pointer to the text that would be the section name
	if(name_string)
	{	//If the macro is this string
		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the phrase name was successfully parsed
			if(eof_song_contains_event(eof_song, name_buffer, eof_selected_track, EOF_EVENT_FLAG_RS_SECTION, 2))
			{	//If the phrase is defined in an event specific to the active track or to the entire project
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	name_string = strcasestr_spec(macro, "IF_RS_NOTES_EXIST_BEFORE_PHRASE_");	//Get a pointer to the text that would be the phrase name
	if(name_string)
	{	//If the macro is this string
		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the phrase name was successfully parsed
			unsigned long match = eof_song_lookup_first_event(eof_song, name_buffer, eof_selected_track, EOF_EVENT_FLAG_RS_PHRASE, 2);
			if(match < eof_song->text_events)
			{	//If there was an instance of the specified phrase applicable to the active track (specifically or project-wide)
				unsigned long matchpos = eof_get_text_event_pos(eof_song, match);	//Get the position of this event in milliseconds

				for(ctr = 1; ctr < eof_song->tracks; ctr++)
				{	//For each track in the project
					if(!eof_track_is_pro_guitar_track(eof_song, ctr))
						continue;	//Skip non pro guitar tracks

					tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
					if(tp->pgnotes)
					{	//If there's at least normal one note in the track
						if(tp->pgnote[0]->pos < matchpos)
						{	//If the first normal note begins before the specified time
							dest_buffer[0] = '\0';
							return 3;	//True
						}
					}
				}
			}
		}

		return 2;	//False
	}

	name_string = strcasestr_spec(macro, "IF_RS_NOTES_AT_OR_AFTER_PHRASE_");	//Get a pointer to the text that would be the phrase name
	if(name_string)
	{	//If the macro is this string
		if(eof_read_macro_string(name_string, name_buffer))
		{	//If the phrase name was successfully parsed
			for(ctr = 1; ctr < eof_song->tracks; ctr++)
			{	//For each track in the project
				unsigned long match;

				if(!eof_track_is_pro_guitar_track(eof_song, ctr))
					continue;	//Skip non pro guitar tracks

				match = eof_song_lookup_first_event(eof_song, name_buffer, ctr, EOF_EVENT_FLAG_RS_PHRASE, 2);
				if(match < eof_song->text_events)
				{	//If there was an instance of the specified phrase applicable to the track (specifically or project-wide)
					unsigned long matchpos = eof_get_text_event_pos(eof_song, match);	//Get the position of this event in milliseconds

					tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
					for(ctr2 = tp->pgnotes; ctr2 > 0; ctr2--)
					{	//For each normal note in the track, in reverse order for better efficiency
						if(tp->pgnote[ctr2 - 1]->pos + tp->pgnote[ctr2 - 1]->length >= matchpos)
						{	//If the note ends at or after the specified time
							dest_buffer[0] = '\0';
							return 3;	//True
						}
					}
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_LINKNEXT"))
	{
		if(eof_notes_macro_pitched_slide_missing_linknext_result)
			return eof_notes_macro_pitched_slide_missing_linknext_result;	//If this result was already found with the PREPROCESS_RS_SLIDE_CHECKS macro, return the cached result

		eof_notes_macro_pitched_slide_missing_linknext[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						(void) eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 2, 1);		//Determine techniques used by this note (including applicable technotes using this string)
						if((tech.slideto > 0) && !tech.linknext)
						{	//If this string of the note slides to a fret, but does not have linknext status
							if(ctr != eof_selected_track)
							{	//If this isn't the active track
								eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
								notectr = tp->pgnotes;	//Set a condition to break from the note loop
								break;	//Break from string loop
							}
							eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_pitched_slide_missing_linknext, sizeof(eof_notes_macro_pitched_slide_missing_linknext) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
							dest_buffer[0] = '\0';
							retval = 3;	//True
							notectr = tp->pgnotes;	//Set a condition to break from the note loop
							break;	//Break from string loop
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_TONE_CHANGES_ON_NOTE"))
	{
		unsigned long tonectr;

		eof_notes_macro_note_starting_on_tone_change[0] = '\0';	//Erase this string
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(tonectr = 0; tonectr < tp->tonechanges; tonectr++)
			{	//For each tone change in this track
				for(notectr = 0; notectr < tp->pgnotes; notectr++)
				{	//For each normal note in this track
					if(tp->pgnote[notectr]->pos > tp->tonechange[tonectr].start_pos)
						break;	//If this and all remaining notes occur after the tone change, stop checking notes for this track

					if(tp->pgnote[notectr]->pos == tp->tonechange[tonectr].start_pos)
					{	//If this note starts exactly at this tone change's timestamp
						if(ctr != eof_selected_track)
						{	//If this isn't the active track
							eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
							tonectr = tp->tonechanges;		//Trigger a condition to break out of tone loop
							break;	//Break out of note loop
						}
						eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_note_starting_on_tone_change, sizeof(eof_notes_macro_note_starting_on_tone_change) - 1, "%s -diff %u: pos %s (%s)", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string, tp->tonechange[tonectr].name);	//Write a string identifying the offending note
						dest_buffer[0] = '\0';
						retval = 3;	//True
						break;	//Stop processing the rest of this track
					}
				}
			}
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_RS_NOTES_TO_SOON_AFTER_COUNT_PHRASE"))
	{
		if(eof_blclick_released != 0)
		{	//If a beat marker click and drag operation is NOT in progress
			unsigned long match = eof_song_lookup_first_event(eof_song, "COUNT", eof_selected_track, EOF_EVENT_FLAG_RS_PHRASE, 2);
			if(match < eof_song->text_events)
			{	//If there was an instance of the COUNT phrase applicable to the active track (specifically or project-wide)
				unsigned num = 0, den = 0;
				unsigned long matchbeat = eof_get_text_event_beat(eof_song, match);	//Get the beat containing the event

				if(eof_get_effective_ts(eof_song, &num, &den, matchbeat, 0))
				{	//If the time signature of the beat containing the event could be determined
					if(matchbeat + num < eof_song->beats)
					{	//If the beat that would be one measure further into the chart exists
						unsigned long targetpos = eof_song->beat[matchbeat + num]->pos;	//The position of that beat

						for(ctr = 1; ctr < eof_song->tracks; ctr++)
						{	//For each track in the project
							if(!eof_track_is_pro_guitar_track(eof_song, ctr))
								continue;	//Skip non pro guitar tracks

							tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
							if(tp->pgnotes)
							{	//If there's at least one normal note in the track
								if(tp->pgnote[0]->pos < targetpos)
								{	//If the first note begins before the specified time
									dest_buffer[0] = '\0';
									return 3;	//True
								}
							}
						}
					}
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RS_ONLY_ONE_TONE_CHANGE"))
	{
		if(tp)
		{	//If the active track is a pro guitar track
			eof_track_rebuild_rs_tone_names_list_strings(eof_selected_track, 1);
			if(eof_track_rs_tone_names_list_strings_num == 1)
			{	//If only one tone name is used
				eof_track_destroy_rs_tone_names_list_strings();
				dest_buffer[0] = '\0';
				return 3;	//True
			}
			eof_track_destroy_rs_tone_names_list_strings();
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RS_NO_DEFAULT_TONE_DEFINED"))
	{
		if(tp)
		{	//If the active track is a pro guitar track, if there are no tone changes, the tone defined for the arrangement in DLCB is the one automatically in effect so no default needs to be defined
			eof_track_rebuild_rs_tone_names_list_strings(eof_selected_track, 1);
			if(eof_track_rs_tone_names_list_strings_num > 1)
			{	//If multiple tones are used
				if(tp->defaulttone[0] == '\0')
				{
					eof_track_destroy_rs_tone_names_list_strings();
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
			eof_track_destroy_rs_tone_names_list_strings();
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_RS_MORE_THAN_4_TONE_CHANGES"))
	{
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			if(eof_pro_guitar_track_count_unique_tone_changes(tp) > 4)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_NOTE_SUBCEEDS_FHP"))
	{
		unsigned char lowestfret, fhp;

		if(eof_notes_macro_note_subceeding_fhp_result)
			return eof_notes_macro_note_subceeding_fhp_result;	//If this result was already found with the PREPROCESS_RS_FHP_CHECKS macro, return the cached result

		eof_notes_macro_note_subceeding_fhp[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(ctr2 = 0; ctr2 < tp->pgnotes; ctr2++)
			{	//For each normal note in the track
				lowestfret = eof_pro_guitar_note_lowest_fret(tp, ctr2);	//Find the lowest used fret for the note
				fhp = eof_pro_guitar_track_find_effective_fret_hand_position(tp, tp->pgnote[ctr2]->type, tp->pgnote[ctr2]->pos);	//Find if there's a fret hand position in effect for the note
				if(lowestfret && fhp && (lowestfret < fhp))
				{	//If there is a fretted string for this note, and it is below the defined FHP (if any)
					if(ctr != eof_selected_track)
					{	//If this isn't the active track
						eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
						break;	//Stop processing the rest of this track
					}
					eof_notes_panel_print_time(tp->pgnote[ctr2]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_note_subceeding_fhp, sizeof(eof_notes_macro_note_subceeding_fhp) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[ctr2]->type, time_string);	//Write a string identifying the offending note
					dest_buffer[0] = '\0';
					retval = 3;	//True
					break;	//Stop processing the rest of this track
				}
			}
		}

		return retval;
	}

	count_string = strcasestr_spec(macro, "IF_ACTIVE_TRACK_RS_ANY_NON_TAP_NOTE_EXCEEDS_FHP_BY_");	//Get a pointer to the text that would be the fret count
	if(count_string)
	{	//If the macro is this string
		unsigned char highestfret, fhp;
		unsigned long fretcount;

		if(!eof_read_macro_number(count_string, &fretcount))
			return 2;	//If the fret number was not successfully parsed, cancel processing of this macro
		if(eof_notes_macro_note_exceeding_fhp_result && (fretcount == eof_notes_macro_preprocess_rs_fhp_checks_target_fret))
			return eof_notes_macro_note_exceeding_fhp_result;	//If this result was already found with the PREPROCESS_RS_FHP_CHECKS macro, return the cached result

		eof_notes_macro_note_exceeding_fhp[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro

		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(ctr2 = 0; ctr2 < tp->pgnotes; ctr2++)
			{	//For each normal note in the track
				if(!(tp->pgnote[ctr2]->flags & EOF_PRO_GUITAR_NOTE_FLAG_TAP))
				{	//If this isn't a note with tap status
					highestfret = eof_pro_guitar_note_highest_fret(tp, ctr2);	//Find the highest used fret for the note
					fhp = eof_pro_guitar_track_find_effective_fret_hand_position(tp, tp->pgnote[ctr2]->type, tp->pgnote[ctr2]->pos);	//Find if there's a fret hand position in effect for the note
					if(highestfret && fhp && (highestfret > fhp + fretcount))
					{	//If there is a fretted string for this note, and it is exceeds the given the defined FHP (if any) by the given amount
						if(ctr != eof_selected_track)
						{	//If this isn't the active track
							eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
							break;	//Stop processing the rest of this track
						}
						eof_notes_panel_print_time(tp->pgnote[ctr2]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_note_exceeding_fhp, sizeof(eof_notes_macro_note_exceeding_fhp) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[ctr2]->type, time_string);	//Write a string identifying the offending note
						dest_buffer[0] = '\0';
						retval = 3;	//True
						break;	//Stop processing the rest of this track
					}
				}
			}
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_END_FRET"))
	{
		if(eof_notes_macro_pitched_slide_missing_end_fret_result)
			return eof_notes_macro_pitched_slide_missing_end_fret_result;	//If this result was already found with the PREPROCESS_RS_SLIDE_CHECKS macro, return the cached result

		eof_notes_macro_pitched_slide_missing_end_fret[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						//Determine techniques used by this note (including applicable technotes using this string), do NOT assume a slide end fret if none is defined
						unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 4, 1);
						if(retflags & (EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_UP | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_DOWN))
						{	//If the note uses slide technique on this string
							if(tech.slideto < 0)
							{	//If no end of slide position is actually defined
								if(ctr != eof_selected_track)
								{	//If this isn't the active track
									eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
									notectr = tp->pgnotes;	//Set a condition to break from the note loop
									break;	//Break from string loop
								}
								eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
								snprintf(eof_notes_macro_pitched_slide_missing_end_fret, sizeof(eof_notes_macro_pitched_slide_missing_end_fret) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
								dest_buffer[0] = '\0';
								retval = 3;	//True
								notectr = tp->pgnotes;	//Set a condition to break from the note loop
								break;	//Break from string loop
							}
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_BENDS_LACK_STRENGTH_DEFINITION"))
	{
		if(eof_notes_macro_bend_missing_strength_result)
			return eof_notes_macro_bend_missing_strength_result;	//If this result was already found with the PREPROCESS_RS_OTHER_TECHNIQUE_CHECKS macro, with the same parameter, return the cached result

		eof_notes_macro_bend_missing_strength[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						if(tp->pgnote[notectr]->frets[stringnum])
						{	//If the string is not an open note
							//Determine techniques used by this note (including applicable technotes using this string)
							unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 4, 1);
							if(retflags & EOF_PRO_GUITAR_NOTE_FLAG_BEND)
							{	//If the note uses bend technique on this string
								if((tech.bend == 0) && (tech.bend_defined == 0))
								{	//If no bend strength is actually defined (allowing for a bend strength of zero having been defined)
									if(ctr != eof_selected_track)
									{	//If this isn't the active track
										eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
										notectr = tp->pgnotes;	//Set a condition to break from note loop
										break;	//Break from string loop
									}
									eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
									snprintf(eof_notes_macro_bend_missing_strength, sizeof(eof_notes_macro_bend_missing_strength) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
									dest_buffer[0] = '\0';
									retval = 3;	//True
									notectr = tp->pgnotes;	//Set a condition to break from note loop
									break;	//Break from string loop
								}
							}
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_OPEN_NOTES_BEND"))
	{
		if(eof_notes_macro_open_note_bend_result)
			return eof_notes_macro_open_note_bend_result;	//If this result was already found with the PREPROCESS_RS_OTHER_TECHNIQUE_CHECKS macro, with the same parameter, return the cached result

		eof_notes_macro_open_note_bend[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						if(tp->pgnote[notectr]->frets[stringnum] == 0)
						{	//If the string is an open note
							//Determine techniques used by this note (including applicable technotes using this string)
							unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 4, 1);
							if(retflags & EOF_PRO_GUITAR_NOTE_FLAG_BEND)
							{	//If the note uses bend technique on this string
								if(ctr != eof_selected_track)
								{	//If this isn't the active track
									eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
									notectr = tp->pgnotes;	//Set a condition to break from note loop
									break;	//Break from string loop
								}
								eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
								snprintf(eof_notes_macro_open_note_bend, sizeof(eof_notes_macro_open_note_bend) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
								dest_buffer[0] = '\0';
								retval = 3;	//True
								notectr = tp->pgnotes;	//Set a condition to break from note loop
								break;	//Break from string loop
							}
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	count_string = strcasestr_spec(macro, "IF_RS_SECTION_COUNT_REACHES_");	//Get a pointer to the text that would be the RS section count
	if(count_string)
	{	//If the macro is this string
		if(eof_song)
		{
			unsigned long target_count = 0;

			if(eof_read_macro_number(count_string, &target_count))
			{	//If the RS section count was successfully parsed
				for(ctr = 0; ctr < eof_song->beats; ctr++)
				{	//For each beat in the chart
					if(eof_song->beat[ctr]->contained_rs_section_event >= 0)
					{	//If this beat has a Rocksmith section
						count++;	//Update Rocksmith section instance counter
					}
				}

				if(count >= target_count)
				{	//If there are at least as many RS sections as were being tested for
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	count_string = strcasestr_spec(macro, "IF_ACTIVE_TRACK_RS_ANY_FHP_EXCEEDS_");	//Get a pointer to the text that would be the FHP value
	if(count_string)
	{	//If the macro is this string
		unsigned long target_fhp = 0;

		eof_notes_macro_fhp_exceeding_number[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &target_fhp))
		{	//If the fhp was successfully parsed
			for(ctr = 1; ctr < eof_song->tracks; ctr++)
			{	//For each track in the project
				if(!eof_track_is_pro_guitar_track(eof_song, ctr))
					continue;	//Skip non pro guitar tracks
				if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
					continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

				tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
				for(ctr2 = 0; ctr2 < tp->handpositions; ctr2++)
				{	//For each fret hand position in the track
					if(tp->handposition[ctr2].end_pos + tp->capo > target_fhp)
					{	//If the target FHP is surpassed
							if(ctr != eof_selected_track)
							{	//If this isn't the active track
								eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
								break;	//Stop processing the rest of this track
							}
							eof_notes_panel_print_time(tp->handposition[ctr2].start_pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_fhp_exceeding_number, sizeof(eof_notes_macro_fhp_exceeding_number) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->handposition[ctr2].difficulty, time_string);	//Write a string identifying the offending FHP
							dest_buffer[0] = '\0';
							retval = 3;	//True
							break;	//Stop processing the rest of this track
						}
					}
				}
			}

		return retval;
	}

	count_string = strcasestr_spec(macro, "IF_ACTIVE_TRACK_RS_ANY_NOTE_EXCEEDS_FRET_");	//Get a pointer to the text that would be the fret value
	if(count_string)
	{	//If the macro is this string
		unsigned long target_fret = 0;

		eof_notes_macro_note_exceeding_fret[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &target_fret))
		{	//If the fret value was successfully parsed
			for(ctr = 1; ctr < eof_song->tracks; ctr++)
			{	//For each track in the project
				if(!eof_track_is_pro_guitar_track(eof_song, ctr))
					continue;	//Skip non pro guitar tracks
				if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
					continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

				tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
				for(notectr = 0;  notectr < tp->pgnotes; notectr++)
				{	//For each normal note in the track
					if(eof_get_pro_guitar_note_highest_fret_value(tp->pgnote[notectr]) > target_fret)
					{	//If this note uses a fret higher than the target
						if(ctr != eof_selected_track)
						{	//If this isn't the active track
							eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
							break;	//Stop processing the rest of this track
						}
						eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_note_exceeding_fret, sizeof(eof_notes_macro_note_exceeding_fret) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
						dest_buffer[0] = '\0';
						retval = 3;	//True
						break;	//Stop processing the rest of this track
					}
				}
			}
		}

		return retval;
	}

	count_string = strcasestr_spec(macro, "IF_ACTIVE_TRACK_RS_ANY_NOTE_EXCEEDS_DIFF_");	//Get a pointer to the text that would be the difficulty number
	if(count_string)
	{	//If the macro is this string
		unsigned long target_diff = 0;

		eof_notes_macro_note_exceeding_diff[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &target_diff))
		{	//If the difficulty number was successfully parsed
			for(ctr = 1; ctr < eof_song->tracks; ctr++)
			{	//For each track in the project
				if(!eof_track_is_pro_guitar_track(eof_song, ctr))
					continue;	//Skip non pro guitar tracks
				if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
					continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

				tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
				for(notectr = 0;  notectr < tp->pgnotes; notectr++)
				{	//For each normal note in the track
					if(tp->pgnote[notectr]->type > target_diff)
					{	//If this note uses a difficulty higher than the target
						if(ctr != eof_selected_track)
						{	//If this isn't the active track
							eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
							break;	//Stop processing the rest of this track
						}
						eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_note_exceeding_diff, sizeof(eof_notes_macro_note_exceeding_diff) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
						dest_buffer[0] = '\0';
						retval = 3;	//True
						break;	//Stop processing the rest of this track
					}
				}
			}
		}

		return retval;
	}

	count_string = strcasestr_spec(macro, "IF_ACTIVE_TRACK_RS_ANY_SLIDES_EXCEED_FRET_");	//Get a pointer to the text that would be the fret number
	if(count_string)
	{	//If the macro is this string
		unsigned long target_fret;

		if(!eof_read_macro_number(count_string, &target_fret))
			return 2;		//If the fret number was not successfully parsed, cancel processing of this macro
		if(eof_notes_macro_slide_exceeding_fret_result && (eof_notes_macro_preprocess_rs_slide_checks_target_fret == target_fret))
			return eof_notes_macro_slide_exceeding_fret_result;	//If this result was already found with the PREPROCESS_RS_SLIDE_CHECKS macro, with the same parameter, return the cached result

		eof_notes_macro_slide_exceeding_fret[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro

		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						//Determine techniques used by this note (including applicable technotes using this string), do NOT assume a slide end fret if none is defined
						unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 4, 1);
						if(retflags & (EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_UP | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_DOWN | EOF_PRO_GUITAR_NOTE_FLAG_UNPITCH_SLIDE))
						{	//If the note uses slide technique on this string
							if(((tech.slideto > 0) && (tech.slideto > target_fret)) || ((tech.unpitchedslideto > 0) && (tech.unpitchedslideto > target_fret)))
							{	//If a pitched or unpitched slide goes above the target fret
								if(ctr != eof_selected_track)
								{	//If this isn't the active track
									eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
									notectr = tp->pgnotes;	//Set a condition to break from note loop
									break;	//Break from string loop
								}
								eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
								snprintf(eof_notes_macro_slide_exceeding_fret, sizeof(eof_notes_macro_slide_exceeding_fret) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
								dest_buffer[0] = '\0';
								retval = 3;	//True
								notectr = tp->pgnotes;	//Set a condition to break from note loop
								break;	//Break from string loop
							}
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_RS_BASS_TRACK_STRING_COUNT_EXCEEDED"))
	{
		if(tp)
		{	//If the active track is a pro guitar track
			if(tp->arrangement == EOF_BASS_ARRANGEMENT)
			{	//If the active track is a bass arrangement
				for(notectr = 0;  notectr < tp->pgnotes; notectr++)
				{	//For each normal note in the track
					if(tp->pgnote[notectr]->note >= 16)
					{	//If this note uses any more than the first four strings
						dest_buffer[0] = '\0';
						return 3;	//True
					}
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_INACTIVE_TRACKS_HAVE_RS_WARNINGS"))
	{
		if(eof_notes_inactive_track_has_rs_warnings)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_INACTIVE_TRACKS_HAVE_RS_ERRORS"))
	{
		if(eof_notes_inactive_track_has_rs_errors)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_TECH_NOTES_LACK_TARGET"))
	{
		eof_notes_macro_tech_note_missing_target[0] = '\0';	//Erase this string
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->technotes; notectr++)
			{	//For each tech note in the track
				if(!eof_pro_guitar_tech_note_overlaps_a_note(tp, notectr, tp->technote[notectr]->note, NULL))
				{	//If this tech note doesn't overlap a note on any string
					if(ctr != eof_selected_track)
					{	//If this isn't the active track
						eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
						break;	//Stop processing the rest of this track
					}
					eof_notes_panel_print_time(tp->technote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_tech_note_missing_target, sizeof(eof_notes_macro_tech_note_missing_target) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->technote[notectr]->type, time_string);	//Write a string identifying the offending note
					dest_buffer[0] = '\0';
					retval = 3;	//True
					break;	//Stop processing the rest of this track so inactive tracks can be checked for warnings
				}
			}
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_TECHNIQUES_MISSING_SUSTAIN"))
	{	//If the macro is this string
		if(eof_notes_macro_technique_missing_sustain_result)
			return eof_notes_macro_technique_missing_sustain_result;	//If this result was already found with the PREPROCESS_RS_OTHER_TECHNIQUE_CHECKS macro, with the same parameter, return the cached result

		eof_notes_macro_technique_missing_sustain[0] = '\0';	//Erase this string
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						//Determine techniques used by this note (including applicable technotes using this string), do NOT assume a slide end fret if none is defined
						unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 2, 1);

						if(retflags & (EOF_PRO_GUITAR_NOTE_FLAG_BEND | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_UP | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_DOWN | EOF_PRO_GUITAR_NOTE_FLAG_UNPITCH_SLIDE | EOF_PRO_GUITAR_NOTE_FLAG_VIBRATO | EOF_NOTE_FLAG_IS_TREMOLO))
						{	//If this string uses any techniques that require sustain
							if(tech.length < 5)
							{	//If the gem for this string would export without at least 5ms of sustain (any amount of sustain less than 5ms was considered as likely to be mis-read by the game's pitch detection)
								if(ctr != eof_selected_track)
								{	//If this isn't the active track
									eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
									notectr = tp->pgnotes;	//Set a condition to break from note loop
									break;	//Break from string loop
								}
								eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
								snprintf(eof_notes_macro_technique_missing_sustain, sizeof(eof_notes_macro_technique_missing_sustain) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
								dest_buffer[0] = '\0';
								retval = 3;	//True
								notectr = tp->pgnotes;	//Trigger a condition to break out of the note loop to end processing the rest of this track
								break;	//Break from string loop
							}
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_NOTES_NAME_MAJ_CONFLICT"))
	{	//If the macro is this string
		eof_notes_macro_note_name_maj_conflict[0] = '\0';	//Erase this string
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				if(strstr(tp->pgnote[notectr]->name, "maj"))
				{	//If the note is manually named to contain "maj" in lowercase
					if(ctr != eof_selected_track)
					{	//If this isn't the active track
						eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
						break;	//Break from note loop
					}
					eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
					snprintf(eof_notes_macro_note_name_maj_conflict, sizeof(eof_notes_macro_note_name_maj_conflict) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
					dest_buffer[0] = '\0';
					retval = 3;	//True
					break;	//Break from note loop
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_RS_ANY_FINGER_VIOLATIONS"))
	{	//If the macro is this string
		unsigned char unused = 0;

		eof_notes_macro_finger_violations[0] = '\0';	//Erase this string
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						int status = eof_pro_guitar_note_derive_string_fingering(eof_song, ctr, notectr, stringnum, &unused);

						if(status < 0)
						{	//If this string of this note was determined to have a finger or handshape violation
							if(ctr != eof_selected_track)
							{	//If this isn't the active track
								eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
								notectr = tp->pgnotes;	//Set a condition to break from note loop
								break;	//Break from string loop
							}
							eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_finger_violations, sizeof(eof_notes_macro_finger_violations) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
							dest_buffer[0] = '\0';
							switch(status)
							{
								case -1:
									snprintf(eof_notes_macro_finger_violations_reason, sizeof(eof_notes_macro_finger_violations_reason) - 1, "Open note has defined fingering");
									break;
								case -2:
									snprintf(eof_notes_macro_finger_violations_reason, sizeof(eof_notes_macro_finger_violations_reason) - 1, "Defined fretting/fingering contradicts FHP");
									break;
								case -3:
									snprintf(eof_notes_macro_finger_violations_reason, sizeof(eof_notes_macro_finger_violations_reason) - 1, "Contradicts handshape (uses string outside base)");
									break;
								case -4:
									snprintf(eof_notes_macro_finger_violations_reason, sizeof(eof_notes_macro_finger_violations_reason) - 1, "Contradicts handshape (fret differs from base)");
									break;
								case -5:
									snprintf(eof_notes_macro_finger_violations_reason, sizeof(eof_notes_macro_finger_violations_reason) - 1, "Contradicts handshape (fingering differs from base)");
									break;
							}
							retval = 3;	//True
							notectr = tp->pgnotes;	//Trigger a condition to break out of the note loop to end processing the rest of this track
							break;	//Break from string loop
						}
					}
				}
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		return retval;
	}

	//A pro guitar track is active and dynamic difficulty is in effect
	if(!ustricmp(macro, "IF_RS_TRACK_HAS_DYNAMIC_DIFFICULTY"))
	{
		if(tp)
		{
			if(eof_song->track[eof_selected_track]->flags & EOF_TRACK_FLAG_UNLIMITED_DIFFS)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_conditional_rs_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_conditional_track_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long tracknum, tracksize, ctr, ctr2, ctr3, lead = 0, rhythm = 0, bass = 0, diff;
	int retval = 2;	//Consider this false unless an offending instance in the active track is found
	char *count_string;
	char restore_tech_view = 0;			//If tech view is in effect, it is temporarily disabled so that the correct note set can be examined
	EOF_PRO_GUITAR_TRACK *tp = NULL;
	char time_string[15] = {0};
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	if(eof_selected_beat >= eof_song->beats)
		eof_selected_beat = 0;	//If eof_selected_beat had become invalid, select the first beat
	tracknum = eof_song->track[eof_selected_track]->tracknum;
	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	if(eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		tp = eof_song->pro_guitar_track[tracknum];	//If the active track is a pro guitar track, cache the pointer to the track data

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing conditional track Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	//The vocal track is active
	if(!ustricmp(macro, "IF_IS_VOCAL_TRACK"))
	{
		if(eof_vocals_selected)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The active track is a legacy guitar track
	if(!ustricmp(macro, "IF_IS_LEGACY_GUITAR_TRACK"))
	{
		if(eof_track_is_legacy_guitar(eof_song, eof_selected_track))
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A pro guitar track is active
	if(!ustricmp(macro, "IF_IS_PRO_GUITAR_TRACK"))
	{
		if(tp)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//One of the drum tracks is active
	if(!ustricmp(macro, "IF_IS_DRUM_TRACK"))
	{
		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The Phase Shift drum track is active
	if(!ustricmp(macro, "IF_IS_PS_DRUM_TRACK"))
	{
		if(eof_selected_track == EOF_TRACK_DRUM_PS)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The bonus pro guitar track is active
	if(!ustricmp(macro, "IF_IS_BONUS_PRO_GUITAR_TRACK"))
	{
		if(eof_selected_track == EOF_TRACK_PRO_GUITAR_B)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A GHL format track is active
	if(!ustricmp(macro, "IF_IS_GHL_TRACK"))
	{
		if(eof_track_is_ghl_mode(eof_song, eof_selected_track))
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A non GHL mode legacy guitar track
	if(!ustricmp(macro, "IF_IS_FIVE_BUTTON_GUITAR_TRACK"))
	{
		if((eof_song->track[eof_selected_track]->track_behavior == EOF_GUITAR_TRACK_BEHAVIOR) && (eof_song->track[eof_selected_track]->track_behavior != EOF_PRO_GUITAR_TRACK_BEHAVIOR) && !eof_track_is_ghl_mode(eof_song, eof_selected_track))
		{	//If the active track is a guitar track, but not a pro guitar track and not a GHL track
			if(!eof_track_is_ghl_mode(eof_song, eof_selected_track) && (!eof_track_is_pro_guitar_track(eof_song, eof_selected_track)))
			{	//If it's not a GHL track or a pro guitar track
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//A GHL mode legacy guitar track or a pro guitar track is active
	if(!ustricmp(macro, "IF_IS_NON_FIVE_BUTTON_GUITAR_TRACK"))
	{
		if((eof_song->track[eof_selected_track]->track_behavior == EOF_GUITAR_TRACK_BEHAVIOR) && (eof_track_is_ghl_mode(eof_song, eof_selected_track) || tp))
		{	//If the active track is a guitar track and it's either a GHL track or a pro guitar track
			if(eof_track_is_ghl_mode(eof_song, eof_selected_track) || (eof_track_is_pro_guitar_track(eof_song, eof_selected_track)))
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//A non GHL mode legacy guitar track, or the keys track
	if(!ustricmp(macro, "IF_IS_FIVE_BUTTON_GUITAR_OR_KEYS_TRACK"))
	{
		if((eof_song->track[eof_selected_track]->track_behavior == EOF_GUITAR_TRACK_BEHAVIOR) || (eof_song->track[eof_selected_track]->track_behavior == EOF_PRO_GUITAR_TRACK_BEHAVIOR) || (eof_selected_track == EOF_TRACK_KEYS))
		{	//If the active track is a guitar track, or the keys track
			if(!eof_track_is_ghl_mode(eof_song, eof_selected_track) && (!eof_track_is_pro_guitar_track(eof_song, eof_selected_track)))
			{	//If it's not a GHL track or a pro guitar track
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	//A legacy, GHL or pro guitar track is active
	if(!ustricmp(macro, "IF_IS_ANY_GUITAR_TRACK"))
	{
		if((eof_song->track[eof_selected_track]->track_behavior == EOF_GUITAR_TRACK_BEHAVIOR) || (eof_song->track[eof_selected_track]->track_behavior == EOF_PRO_GUITAR_TRACK_BEHAVIOR))
		{	//If the active track is a guitar track
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A track that is compatible with Rock Band 3 is active
	if(!ustricmp(macro, "IF_IS_ANY_ROCK_BAND_3_TRACK"))
	{
		if(eof_track_is_rock_band_3_compatible(eof_song, eof_selected_track))
		{	//If the active track is compatible with Rock Band 3
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A Rock Band 3 guitar pro guitar track is active
	if(!ustricmp(macro, "IF_IS_ROCK_BAND_3_PRO_GUITAR_TRACK"))
	{
		if((eof_selected_track == EOF_TRACK_PRO_GUITAR) || (eof_selected_track == EOF_TRACK_PRO_GUITAR_22))
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//A Rock Band 3 bass pro guitar track is active
	if(!ustricmp(macro, "IF_IS_ROCK_BAND_3_PRO_BASS_TRACK"))
	{
		if((eof_selected_track == EOF_TRACK_PRO_BASS) || (eof_selected_track == EOF_TRACK_PRO_BASS_22))
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active track's lane count is a specific number
	count_string = strcasestr_spec(macro, "IF_TRACK_LANE_COUNT_IS_");	//Get a pointer to the text that would be the difficulty number
	if(count_string)
	{	//If the macro is this string
		unsigned long lanecount;

		if(eof_track_is_legacy_track(eof_song, eof_selected_track) || eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		{	//If a legacy or pro guitar track is active
			if(eof_read_macro_number(count_string, &lanecount))
			{	//If the lane count number was successfully parsed
				if(eof_count_track_lanes(eof_song, eof_selected_track) == lanecount)
				{	//If the number is the active track's lane count
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	//A track that is in BEATABLE mode is active
	if(!ustricmp(macro, "IF_IS_BEATABLE_TRACK"))
	{
		if(eof_track_is_beatable_mode(eof_song, eof_selected_track))
		{	//If the active track is in BEATABLE mode
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The dance track is active
	if(!ustricmp(macro, "IF_IS_DANCE_TRACK"))
	{
		if(eof_selected_track == EOF_TRACK_DANCE)
		{	//If the active track is the dance track
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The keys track is active
	if(!ustricmp(macro, "IF_IS_KEYS_TRACK"))
	{
		if(eof_selected_track == EOF_TRACK_KEYS)
		{	//If the active track is the dance track
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active difficulty has notes with a specific gem count
	count_string = strcasestr_spec(macro, "IF_TRACK_DIFF_HAS_NOTES_WITH_GEM_COUNT_");	//Get a pointer to the text that would be the gem count
	if(count_string)
	{	//If the macro is this string
		unsigned long gemcount;

		if(eof_read_macro_number(count_string, &gemcount))
		{	//If the gem count was successfully parsed
			if(eof_count_num_notes_with_gem_count(gemcount))
			{	//If there's at least one note in this track difficulty with the specified number of gems
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_DIFF_HAS_INVALID_DRUM_CHORDS"))
	{
		eof_notes_macro_invalid_drum_chord_warning[0] = '\0';	//Erase these strings
		eof_notes_macro_invalid_drum_chord[0] = '\0';
		if((eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR) && (eof_note_type != EOF_NOTE_SPECIAL))
		{	//If either drum track is active, and the BRE difficulty (used for defining drum fills instead of playable notes) isn't active
			for(ctr = 0; ctr < tracksize; ctr++)
			{	//For each note in the track
				if(eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type)
				{	//If the note is in the active difficulty
					unsigned char note = eof_get_note_note(eof_song, eof_selected_track, ctr);
					unsigned char flam = eof_get_note_flam(eof_song, eof_selected_track, ctr);
					unsigned long flags = eof_get_note_flags(eof_song, eof_selected_track, ctr);
					unsigned char handcount = 0, footcount = 0, secondpedal = 0, specialwarning = 0;

					if(note & 1)
					{	//Bass drum
						footcount++;
						note &= ~1;	//Clear this bit, this gem is played with a foot and not with a hand
						if(flam & 1)
						{	//Bass drum flam
							footcount++;
							flam &= ~1;	//Clear this flam bit, this gem requires an extra foot and not a hand
						}
						if(flags & EOF_DRUM_NOTE_FLAG_DBASS)
						{	//Expert+ bass drum
							secondpedal = 1;	//Track this
						}
					}
					if((note & 4) && (flags & EOF_DRUM_NOTE_FLAG_Y_CYMBAL) && (flags & EOF_DRUM_NOTE_FLAG_Y_HI_HAT_PEDAL) && !(flags & EOF_DRUM_NOTE_FLAG_Y_COMBO))
					{	//If this is a yellow cymbal with no yellow tom, and is marked as a pedal controlled hi hat note
						footcount++;
						note &= ~4;	//Clear this bit, this gem is played with a foot and not with a hand
						if(secondpedal)
						{	//Double bass implies both feet are busy at the time, so a pedal controlled hi hat is questionable
							specialwarning = 1;
						}
					}
					if((note & 4) && (flags & EOF_DRUM_NOTE_FLAG_Y_COMBO))
					{	//If this is a yellow cymbal+tom combo gem
						handcount++;		//It requires another hand to play
					}
					if((note & 8) && (flags & EOF_DRUM_NOTE_FLAG_B_COMBO))
					{	//If this is a blue cymbal+tom combo gem
						handcount++;		//It requires another hand to play
					}
					if((note & 16) && (flags & EOF_DRUM_NOTE_FLAG_G_COMBO))
					{	//If this is a green cymbal+tom combo gem
						handcount++;		//It requires another hand to play
					}
					handcount += eof_note_count_colors_bitmask(note);	//All other drum gems are played with one hand each
					handcount += eof_note_count_colors_bitmask(flam);	//Each drum gem that is a flam also requires a second hand to hit
					if((handcount > 2) || (footcount > 2) || specialwarning)
					{	//If this drum note would take more than two hands/feet to play
						if(specialwarning)
						{	//Warn about an implied charting error
							snprintf(eof_notes_macro_invalid_drum_chord_warning, sizeof(eof_notes_macro_invalid_drum_chord_warning) - 1, "At least one drum chord implies using > 2 feet:");
						}
						else
						{	//Warn about an overt charting error (requiring more than 2 hands or 2 feet at any one time
							char *str1 = "hands and feet";
							char *str2 = "hands";
							char *str3 = "feet";
							char *warning;
							if(handcount > 2)
							{
								if(footcount > 2)
									warning = str1;	//Warn about needing > 2 hand and > 2 feet
								else
									warning = str2;	//Warn about needing > 2 hands
							}
							else
								warning = str3;	//Warn about needing > 2 feet

							snprintf(eof_notes_macro_invalid_drum_chord_warning, sizeof(eof_notes_macro_invalid_drum_chord_warning) - 1, "At least one drum chord uses > 2 %s:", warning);
						}
						eof_notes_panel_print_time(eof_get_note_pos(eof_song, eof_selected_track, ctr), time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_invalid_drum_chord, sizeof(eof_notes_macro_invalid_drum_chord) - 1, "%s - diff %u : pos %s", eof_song->track[eof_selected_track]->name, eof_get_note_type(eof_song, eof_selected_track, ctr), time_string);	//Write a string identifying the offending note
						dest_buffer[0] = '\0';
						return 3;	//True
					}
				}
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_HAS_NO_SOLOS"))
	{
		if(!eof_get_num_solos(eof_song, eof_selected_track))
		{	//If there are no solos in the active track
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_HAS_NO_STAR_POWER"))
	{
		if(eof_selected_track == EOF_TRACK_VOCALS)
		{	//The vocals track handles star power on a per lyric line basis
			for(ctr = 0; ctr < eof_get_num_lyric_sections(eof_song, eof_selected_track); ctr++)
			{	//For each lyric line
				EOF_PHRASE_SECTION *ptr = eof_get_lyric_section(eof_song, eof_selected_track, ctr);

				if(ptr && (ptr->flags & EOF_LYRIC_LINE_FLAG_OVERDRIVE))
				{	//If the lyric line was found and it has overdrive status
					return 2;	//False
				}
			}
		}
		else if(eof_get_num_star_power_paths(eof_song, eof_selected_track))
		{	//If there are star power phrases in the active track
			return 2;	//False
		}

		dest_buffer[0] = '\0';
		return 3;	//True
	}

	if(!ustricmp(macro, "IF_TRACK_HAS_NO_SLIDERS"))
	{
		if(!eof_get_num_sliders(eof_song, eof_selected_track))
		{	//If there are no sliders in the active track
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active drum track has no expert+ bass notes
	if(!ustricmp(macro, "IF_TRACK_HAS_NO_EXPERT_PLUS_BASS"))
	{
		unsigned long i;

		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//If this is a drum track
			for(i = 0; i < tracksize; i++)
			{	//For each note in the track
				if((eof_get_note_type(eof_song, eof_selected_track, i) == EOF_NOTE_AMAZING) && (eof_get_note_note(eof_song, eof_selected_track, i) & 1))
				{	//If the note is in the expert difficulty and has a gem on lane 1 (bass drum)
					if(eof_get_note_flags(eof_song, eof_selected_track, i) & EOF_DRUM_NOTE_FLAG_DBASS)
					{	//If the note has the expert+ double bass status
						return 2;	//False
					}
				}
			}
		}

		//No expert+ bass notes were found
		dest_buffer[0] = '\0';
		return 3;	//True
	}

	//If the active track has no defined difficulty
	if(!ustricmp(macro, "IF_TRACK_DIFFICULTY_UNDEFINED"))
	{
		if(eof_song->track[eof_selected_track]->difficulty == 0xFF)
		{	//If the difficulty level of this track is not defined
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//If the active track has no defined difficulty
	if(!ustricmp(macro, "IF_ANY_TRACK_DIFFICULTY_UNDEFINED"))
	{
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(eof_get_track_size_all(eof_song, ctr))
			{	//If the track has any normal or tech notes
				if(eof_song->track[ctr]->difficulty == 0xFF)
				{	//If the difficulty level of the track is not defined
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}

	//If the active track has at least one note
	if(!ustricmp(macro, "IF_TRACK_IS_POPULATED"))
	{
		if(eof_get_track_size_all(eof_song, eof_selected_track))
		{	//If the active track has any normal or tech notes
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_HAS_DD"))
	{
		if(eof_track_has_dynamic_difficulty(eof_song, eof_selected_track))
		{	//If the active track has the difficulty limit removed
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_NUMBER_IS_DEFINED"))
	{
		if(eof_song && eof_check_string(eof_song->tags->tracknumber))
		{	//If the track number string has anything other than whitespace
			dest_buffer[0] = '\0';
			return 3;	//True
		}
		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_IS_IR_LEAD_ARRANGEMENT"))
	{
		if(eof_detect_immerrock_arrangements(&lead, &rhythm, &bass))
		{	//If the arrangement designations were determined
			if(lead == eof_selected_track)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_IS_IR_RHYTHM_ARRANGEMENT"))
	{
		if(eof_detect_immerrock_arrangements(&lead, &rhythm, &bass))
		{	//If the arrangement designations were determined
			if(rhythm == eof_selected_track)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_ACTIVE_TRACK_IS_IR_BASS_ARRANGEMENT"))
	{
		if(eof_detect_immerrock_arrangements(&lead, &rhythm, &bass))
		{	//If the arrangement designations were determined
			if(bass == eof_selected_track)
			{
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_IR_TRACK_HAS_CHORDS_MISSING_FINGERING"))
	{
		if(eof_count_immerrock_chords_missing_fingering(NULL))
		{	//If at least one chord is missing finger definitions
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	count_string = strcasestr_spec(macro, "IF_ACTIVE_TRACK_PG_NOTE_OCCURS_BEFORE_MILLIS_");	//Get a pointer to the text that would be the millisecond count
	if(count_string)
	{	//If the macro is this string
		unsigned long mscount;

		eof_notes_macro_note_occurs_before_millis[0] = '\0';	//Erase this string
		if(eof_read_macro_number(count_string, &mscount))
		{	//If the millisecond count was successfully parsed
			for(ctr = 1; ctr < eof_song->tracks; ctr++)
			{	//For each track in the project
				if(!eof_track_is_pro_guitar_track(eof_song, ctr))
					continue;	//Skip non pro guitar tracks
				if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
					continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

				tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
				if(tp->pgnotes)
				{	//If there's at least one normal note in the track
					if(tp->pgnote[0]->pos < mscount)
					{	//If the first normal note begins before the specified time
						if(ctr != eof_selected_track)
						{	//If this isn't the active track
							eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
							continue;	//Stop processing the rest of this track
						}
						eof_notes_panel_print_time(tp->pgnote[0]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_note_occurs_before_millis, sizeof(eof_notes_macro_note_occurs_before_millis) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[0]->type, time_string);	//Write a string identifying the offending note
						dest_buffer[0] = '\0';
						retval = 3;	//True
						break;	//Stop processing the rest of this track
					}
				}
			}
		}

		return retval;
	}

	if(!ustricmp(macro, "IF_TRACK_HAS_NO_FHPS"))
	{
		if(tp)
		{	//If the active track is a pro guitar track
			if(tp->handpositions)
			{	//If there is at least one fret hand position defined in this track
				return 2;	//False
			}
		}

		dest_buffer[0] = '\0';
		return 3;	//True
	}

	if(!ustricmp(macro, "IF_TRACK_DIFF_HAS_NO_FHPS"))
	{
		if(tp)
		{	//If the active track is a pro guitar track
			for(ctr = 0; ctr < tp->handpositions; ctr++)
			{	//For each fret hand position defined in this track
				if(tp->handposition[ctr].difficulty == eof_note_type)
				{	//If the fret hand position is in the active track difficulty
					return 2;	//False
				}
			}
		}

		dest_buffer[0] = '\0';
		return 3;	//True
	}

	//The active track has at least one note out of grid snap
	if(!ustricmp(macro, "IF_TRACK_HAS_UNSNAPPED_NOTES"))
	{
		if(!eof_grid_snap_data_generated)
		{	//If grid snap status for notes isn't rebuilt yet since the last chart edit
			eof_track_remove_highlighting(eof_song, eof_selected_track, 2);				//Remove any existing out of grid snap temporary highlighting from the active track
			eof_song_highlight_non_grid_snapped_notes(eof_song, eof_selected_track);	//Re-apply the EOF_NOTE_TFLAG_HIGHLIGHT flag to notes as applicable
		}
		eof_notes_panel_wants_grid_snap_data = 1;
		eof_notes_macro_number_non_grid_snapped_notes = eof_count_track_num_notes_with_tflag(EOF_NOTE_TFLAG_HIGHLIGHT);	//Count the number of notes with the first temporary highlight flag, which is only applied to non grid-snapped notes
		if(eof_notes_macro_number_non_grid_snapped_notes)
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	//The active track has notes in at least two difficulties
	if(!ustricmp(macro, "IF_TRACK_HAS_NOTES_IN_MULTIPLE_DIFFS"))
	{
		restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, eof_selected_track);	//Examine the normal note set only
		diff = eof_get_note_type(eof_song, eof_selected_track, 0);	//The difficulty of the first note in the active track
		for(ctr = 1; ctr < tracksize; ctr++)
		{	//For each note in the active track
			if(eof_get_note_type(eof_song, eof_selected_track, ctr) != diff)
			{	//If this note has a different difficulty than the first note
				eof_menu_track_set_tech_view_state(eof_song, eof_selected_track, restore_tech_view);	//Re-enable tech view if applicable
				dest_buffer[0] = '\0';
				return 3;	//True
			}
		}
		eof_menu_track_set_tech_view_state(eof_song, eof_selected_track, restore_tech_view);	//Re-enable tech view if applicable

		return 2;	//False
	}

	//Track alternate name
	if(!ustricmp(macro, "IF_TRACK_ALT_NAME_DEFINED"))
	{
		if((eof_song->track[eof_selected_track]->flags & EOF_TRACK_FLAG_ALT_NAME) && (eof_song->track[eof_selected_track]->altname[0] != '\0'))
		{
			dest_buffer[0] = '\0';
			return 3;	//True
		}

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_HAS_NO_DRUM_FILLS"))
	{
		unsigned long coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

		if(eof_track_is_drum(eof_song, eof_selected_track))
		{	//If a drum track is active
			for(ctr = 0; ctr < eof_get_track_size(eof_song, eof_selected_track); ctr++)
			{	//For each note in this drum track
				if(eof_get_note_pos(eof_song, eof_selected_track, ctr) >= coda_pos)
					break;	//If this and all remaining notes are at/after the [coda] event, they are not drum fill markers
				if(eof_get_note_type(eof_song, eof_selected_track, ctr) == EOF_NOTE_SPECIAL)
				{	//If this is a note in the BRE tab, it is a drum fill
					return 2;	//False
				}
			}
		}

		dest_buffer[0] = '\0';
		return 3;	//True
	}

	if(!ustricmp(macro, "IF_ANY_TRACK_BRE_ERROR"))
	{
		unsigned long notepos;
		unsigned long bre_start[EOF_TRACKS_MAX], bre_end[EOF_TRACKS_MAX];	//Track the BRE start/stop in each track
		unsigned long coda_pos;	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

		coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);
		eof_notes_macro_bre_error[0] = '\0';	//Erase these strings
		eof_notes_macro_bre_error_reason[0] = '\0';

		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			unsigned long count = 0;

			bre_start[ctr] = bre_end[ctr] = ULONG_MAX;		//Init these to reflect a BRE has not been found for this track yet
			if(!eof_track_is_rock_band_3_compatible(eof_song, ctr))
				continue;	//If this isn't a Rock Band compatible track, skip it

			for(ctr2 = 0; ctr2 < eof_get_track_size(eof_song, ctr); ctr2++)
			{	//For each note in this track
				if(eof_get_note_type(eof_song, ctr, ctr2) != EOF_NOTE_SPECIAL)
					continue;	//If this isn't a note in the BRE tab, skip it

				if(coda_pos != ULONG_MAX)
				{	//If a [coda] event was defined
					notepos = eof_get_note_pos(eof_song, ctr, ctr2);
					if(notepos < coda_pos)
					{	//If a BRE marker is defined before the [coda] event
						if(!eof_track_is_drum(eof_song, ctr))
						{	//If this isn't a drum track
							snprintf(eof_notes_macro_bre_error_reason, sizeof(eof_notes_macro_bre_error_reason) - 1, "BRE incorrectly defined before [coda] event:");
							eof_notes_panel_print_time(notepos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_bre_error, sizeof(eof_notes_macro_bre_error) - 1, "%s : pos %s", eof_song->track[ctr]->name, time_string);	//Write a string identifying the offending BRE marker
							dest_buffer[0] = '\0';
							return 3;	//True
						}
					}
					else
					{	//A BRE marker at/after the [coda] event's position is a valid big rock ending
						count++;
						if(count > 1)
						{	//If more than one BRE is defined in this track
							snprintf(eof_notes_macro_bre_error_reason, sizeof(eof_notes_macro_bre_error_reason) - 1, "BRE defined more than once in a track:");
							eof_notes_panel_print_time(notepos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_bre_error, sizeof(eof_notes_macro_bre_error) - 1, "%s : pos %s", eof_song->track[ctr]->name, time_string);	//Write a string identifying the offending BRE marker
							dest_buffer[0] = '\0';
							return 3;	//True
						}
						if(ctr < EOF_TRACKS_MAX)
						{	//Bounds check
							bre_start[ctr] = notepos;	//Record the start position of this BRE
							bre_end[ctr] = notepos + eof_get_note_length(eof_song, ctr, ctr2);	//Record the end position as well
						}
						for(ctr3 = 1; ctr3 < ctr; ctr3++)
						{	//For each of the previous tracks that were checked
							if((bre_start[ctr3] != ULONG_MAX) && (bre_end[ctr3] != ULONG_MAX))
							{	//If a big rock ending was documented for that track
								if((bre_start[ctr3] != bre_start[ctr]) || (bre_end[ctr3] != bre_end[ctr]))
								{	//If its start/end position are different than this track's big rock ending
									snprintf(eof_notes_macro_bre_error_reason, sizeof(eof_notes_macro_bre_error_reason) - 1, "Tracks define different BRE timings:");
									snprintf(eof_notes_macro_bre_error, sizeof(eof_notes_macro_bre_error) - 1, "%s %lums, %s %lums", eof_song->track[ctr3]->name, bre_start[ctr3], eof_song->track[ctr]->name, bre_start[ctr]);	//Write a string identifying the offending BRE markers
									dest_buffer[0] = '\0';
									return 3;	//True
								}
							}
						}
					}
				}
				else
				{	//No [coda] event is defined, a big rock ending can't exist but a drum fill can
					if(!eof_track_is_drum(eof_song, ctr))
					{
						snprintf(eof_notes_macro_bre_error_reason, sizeof(eof_notes_macro_bre_error_reason) - 1, "BRE incorrectly defined with no [coda] event:");
						eof_notes_panel_print_time(notepos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_bre_error, sizeof(eof_notes_macro_bre_error) - 1, "%s : pos %s", eof_song->track[ctr]->name, time_string);	//Write a string identifying the offending BRE marker
						dest_buffer[0] = '\0';
						return 3;	//True
					}
				}
			}//For each note in this track
		}//For each track in the project

		return 2;	//False
	}

	if(!ustricmp(macro, "IF_TRACK_BRE_DEFINED"))
	{
		unsigned long notepos;
		unsigned long coda_pos;	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

		coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);
		for(ctr2 = 0; ctr2 < eof_get_track_size(eof_song, eof_selected_track); ctr2++)
		{	//For each note in the active track track
			if(eof_get_note_type(eof_song, eof_selected_track, ctr2) != EOF_NOTE_SPECIAL)
				continue;	//If this isn't a note in the BRE tab, skip it

			if(coda_pos != ULONG_MAX)
			{	//If a [coda] event was defined
				notepos = eof_get_note_pos(eof_song, eof_selected_track, ctr2);
				if(notepos >= coda_pos)
				{	//If a BRE marker is defined at/after the [coda] event
					dest_buffer[0] = '\0';
					return 3;	//True
				}
			}
		}

		return 2;	//False
	}


	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_conditional_track_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_seek_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	EOF_PHRASE_SECTION *phraseptr;
	double percent;
	unsigned long sec, ms;
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing seek Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	//Seek position's beat number
	if(!ustricmp(macro, "SEEK_POS_BEAT"))
	{
		unsigned long beatnum = eof_get_beat(eof_song, EOF_SEEK_POS);

		if(beatnum < eof_song->beats)
		{	//The seek position is between the first and last beats
			snprintf(dest_buffer, dest_buffer_size, "%lu", beatnum);
		}
		else
		{
			dest_buffer[0] = '\0';
		}
		return 1;
	}

	//Seek position's measure number
	if(!ustricmp(macro, "SEEK_POS_BEAT_MEASURE"))
	{
		unsigned long beatnum = eof_get_beat(eof_song, EOF_SEEK_POS);

		if(beatnum < eof_song->beats)
		{	//The seek position is between the first and last beats
			if(eof_song->beat[beatnum]->has_ts)
				snprintf(dest_buffer, dest_buffer_size, "%lu", eof_song->beat[beatnum]->measurenum);
			else
				snprintf(dest_buffer, dest_buffer_size, "(TS undef)");
		}

		return 1;
	}

	//Seek position's beat's position in measure
	if(!ustricmp(macro, "SEEK_POS_BEAT_POSITION_IN_MEASURE"))
	{
		unsigned long beatnum = eof_get_beat(eof_song, EOF_SEEK_POS);

		if(beatnum < eof_song->beats)
		{	//The seek position is between the first and last beats
			if(eof_song->beat[beatnum]->has_ts)
				snprintf(dest_buffer, dest_buffer_size, "(Beat %u/%u)", eof_song->beat[beatnum]->beat_within_measure + 1, eof_song->beat[beatnum]->num_beats_in_measure);
			else
				snprintf(dest_buffer, dest_buffer_size, "(TS undef)");
		}
		return 1;
	}

	//Seek hover note (the note at which the seek position is if Feedback input mode is in effect)
	if(!ustricmp(macro, "SEEK_HOVER_NOTE"))
	{
		if(eof_seek_hover_note >= 0)
			snprintf(dest_buffer, dest_buffer_size, "%d", eof_seek_hover_note);
		else
			snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Seek position (honoring the seek timing format specified in user preferences)
	if(!ustricmp(macro, "SEEK_POSITION"))
	{
		if(!eof_display_seek_pos_in_seconds)
		{	//If the seek position is to be displayed as minutes:seconds.milliseconds
			eof_build_mmssms_string(EOF_SEEK_POS, NULL, NULL, NULL, dest_buffer);
		}
		else
		{	//If the seek position is to be displayed as seconds
			ms = (EOF_SEEK_POS) % 1000;
			sec = (EOF_SEEK_POS) / 1000;
			snprintf(dest_buffer, dest_buffer_size, "%lu.%03lus", sec, ms);
		}
		return 1;
	}

	//Seek position in seconds.milliseconds format
	if(!ustricmp(macro, "SEEK_POSITION_SEC"))
	{
		sec = (EOF_SEEK_POS) / 1000;
		ms = (EOF_SEEK_POS) % 1000;
		snprintf(dest_buffer, dest_buffer_size, "%lu.%03lus", sec, ms);

		return 1;
	}

	//Seek position in minutes:seconds.milliseconds format
	if(!ustricmp(macro, "SEEK_POSITION_MIN_SEC"))
	{
		eof_notes_panel_print_time(EOF_SEEK_POS, dest_buffer, 0);	//Print in mm:ss.ms format

		return 1;
	}

	//Seek position as a percentage of the chart's total length
	if(!ustricmp(macro, "SEEK_POSITION_PERCENT"))
	{
		percent = (double)(EOF_SEEK_POS) * 100.0 / eof_chart_length;
		snprintf(dest_buffer, dest_buffer_size, "%.2f", percent);

		return 1;
	}

	//The effective note per second rate of the current grid snap at the current seek position
	if(!ustricmp(macro, "GRID_SNAP_SEEK_POS_LENGTH_NPS"))
	{
		unsigned long pos = EOF_SEEK_POS;

		if((eof_snap_mode != EOF_SNAP_OFF) && (pos < eof_song->beat[eof_song->beats - 1]->pos))
		{	//If grid snap is enabled and the seek position is before the last beat marker
			EOF_SNAP_DATA temp = {0, 0.0, 0, 0.0, 0, 0, 0, 0.0, {0.0}, {0.0}, 0, 0, 0, 0};
			unsigned long beat;

			beat = eof_get_beat(eof_song, pos);		//Find which beat the seek position is in
			if(eof_beat_num_valid(eof_song, beat))
			{	//If the beat was found
				eof_snap_logic(&temp, eof_song->beat[beat]->pos);	//Find grid snap length (in ms) starting at this beat
				if(temp.snap_length)
				{	//If the grid snap length was found
					snprintf(dest_buffer, dest_buffer_size, "%.2fms , %.2fNPS", temp.snap_length, 1000.0 / temp.snap_length);
				}
				else
				{
					snprintf(dest_buffer, dest_buffer_size, "(Error)");
				}
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "(Error)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//The status of whether the seek position is within a defined star power phrase
	if(!ustricmp(macro, "SEEK_SP_STATUS") || !ustricmp(macro, "SEEK_SP_STATUS_CONDITIONAL"))
	{
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_SP_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr)
		{	//If the seek position is within a star power phrase
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within SP phrase (%lums - %lums)", phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_SP_STATUS"))
		{	//If this isn't %SEEK_SP_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within an SP phrase");
		}
		return 1;
	}

	//The status of whether the seek position is within a defined slider phrase
	if(!ustricmp(macro, "SEEK_SLIDER_STATUS") || !ustricmp(macro, "SEEK_SLIDER_STATUS_CONDITIONAL"))
	{
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_SLIDER_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr)
		{	//If the seek position is within a slider phrase
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within slider phrase (%lums - %lums)", phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_SLIDER_STATUS"))
		{	//If this isn't %SEEK_SLIDER_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within a slider phrase");
		}
		return 1;
	}

	//The status of whether the seek position is within a defined solo phrase
	if(!ustricmp(macro, "SEEK_SOLO_STATUS") || !ustricmp(macro, "SEEK_SOLO_STATUS_CONDITIONAL"))
	{
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_SOLO_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr)
		{	//If the seek position is within a solo phrase
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within solo phrase (%lums - %lums)", phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_SOLO_STATUS"))
		{	//If this isn't %SEEK_SOLO_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within a solo phrase");
		}
		return 1;
	}

	//The status of whether the seek position is within a defined trill (special drum roll) phrase
	if(!ustricmp(macro, "SEEK_TRILL_STATUS") || !ustricmp(macro, "SEEK_TRILL_STATUS_CONDITIONAL"))
	{
		char *phrasename1 = "trill phrase";
		char *phrasename2 = "special drum roll";
		char *effectivephrasename = phrasename1;

		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//If the active track is a drum track
			effectivephrasename = phrasename2;
		}
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_TRILL_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr)
		{	//If the seek position is within a trill phrase
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within %s (%lums - %lums)", effectivephrasename, phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_TRILL_STATUS"))
		{	//If this isn't %SEEK_TRILL_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within a %s", effectivephrasename);
		}
		return 1;
	}

	//The status of whether the seek position is within a defined tremolo (drum roll) phrase
	if(!ustricmp(macro, "SEEK_TREMOLO_STATUS") || !ustricmp(macro, "SEEK_TREMOLO_STATUS_CONDITIONAL"))
	{
		char *phrasename1 = "tremolo phrase";
		char *phrasename2 = "drum roll";
		char *effectivephrasename = phrasename1;

		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//If the active track is a drum track
			effectivephrasename = phrasename2;
		}
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_TREMOLO_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr)
		{	//If the seek position is within a trill phrase
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within %s (%lums - %lums)", effectivephrasename, phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_TREMOLO_STATUS"))
		{	//If this isn't %SEEK_TREMOLO_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within a %s", effectivephrasename);
		}
		return 1;
	}

	//The status of whether the seek position is within a defined arpeggio phrase
	if(!ustricmp(macro, "SEEK_ARPEGGIO_STATUS") || !ustricmp(macro, "SEEK_ARPEGGIO_STATUS_CONDITIONAL"))
	{
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_ARPEGGIO_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr && !(phraseptr->flags & EOF_RS_ARP_HANDSHAPE))
		{	//If the seek position is within a arpeggio phrase and is NOT marked as a handshape
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within arpeggio (%lums - %lums)", phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_ARPEGGIO_STATUS"))
		{	//If this isn't %SEEK_ARPEGGIO_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within an arpeggio");
		}
		return 1;
	}

	//The status of whether the seek position is within a defined handshape phrase
	if(!ustricmp(macro, "SEEK_HANDSHAPE_STATUS") || !ustricmp(macro, "SEEK_HANDSHAPE_STATUS_CONDITIONAL"))
	{
		phraseptr = eof_get_section_instance_at_pos(eof_song, eof_selected_track, EOF_ARPEGGIO_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr && (phraseptr->flags & EOF_RS_ARP_HANDSHAPE))
		{	//If the seek position is within a arpeggio phrase and that phrase has the flag to indicate it is a handshape
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within handshape (%lums - %lums)", phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_HANDSHAPE_STATUS"))
		{	//If this isn't %SEEK_HANDSHAPE_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within a handshape");
		}
		return 1;
	}

	if(!ustricmp(macro, "SEEK_RB_SECTION_CONDITIONAL"))
	{
		unsigned long index = 0;

		if(eof_lookup_effective_rockband_section_at_pos(eof_song, EOF_SEEK_POS, eof_selected_track, 0, 0, &index))
		{	//if a section name was found to be in effect at the seek position
			snprintf(dest_buffer, dest_buffer_size, "%s", eof_song->text_event[index]->text);
		}

		return 1;
	}

	if(!ustricmp(macro, "SEEK_IR_SECTION_CONDITIONAL"))
	{
		char section[50];

		if(eof_lookup_immerrock_effective_section_at_pos(eof_song, EOF_SEEK_POS, section, sizeof(section)))
		{	//If a section name was found to be in effect at the seek position
			snprintf(dest_buffer, dest_buffer_size, "%s", section);
		}

		return 1;
	}

	if(!ustricmp(macro, "SEEK_RS_SECTION_CONDITIONAL"))
	{
		char section[50];

		if(eof_lookup_rocksmith_effective_section_at_pos(eof_song, EOF_SEEK_POS, section, sizeof(section)))
		{	//If a section name was found to be in effect at the seek position
			snprintf(dest_buffer, dest_buffer_size, "%s", section);
		}

		return 1;
	}

	//The status of whether the seek position is within a defined lyric line
	if(!ustricmp(macro, "SEEK_LYRIC_LINE_STATUS") || !ustricmp(macro, "SEEK_LYRIC_LINE_STATUS_CONDITIONAL"))
	{
		phraseptr = eof_get_section_instance_at_pos(eof_song, EOF_TRACK_VOCALS, EOF_LYRIC_PHRASE_SECTION, EOF_SEEK_POS);
		dest_buffer[0] = '\0';
		if(phraseptr)
		{	//If the seek position is within a lyric line
			snprintf(dest_buffer, dest_buffer_size, "Seek pos within lyric line (%lums - %lums)", phraseptr->start_pos, phraseptr->end_pos);
		}
		else if(!ustricmp(macro, "SEEK_LYRIC_LINE_STATUS"))
		{	//If this isn't %SEEK_LYRIC_LINE_STATUS_CONDITIONAL%
			snprintf(dest_buffer, dest_buffer_size, "Seek pos is not within a lyric line");
		}
		return 1;
	}

	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_seek_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_rs_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long ctr, ctr2, bitmask, count = 0, notectr, stringnum;
	char time_string[15] = {0};
	char *count_string;
	EOF_PRO_GUITAR_TRACK *tp = NULL;
	EOF_RS_TECHNIQUES tech = {0};
	unsigned char restore_tech_view;
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing Rocksmith Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}


	///PROCESSING MACROS
	//Process the IF_ACTIVE_TRACK_RS_ANY_NOTE_SUBCEEDS_FHP and IF_ACTIVE_TRACK_RS_ANY_NON_TAP_NOTE_EXCEEDS_FHP_BY_# macros together in a combined loop to reduce overhead
	count_string = strcasestr_spec(macro, "PREPROCESS_RS_FHP_CHECKS_");	//Get a pointer to the text that would be the fret count
	if(count_string)
	{	//If the macro is this string
		unsigned char lowestfret, highestfret, fhp, fhp_looked_up;
		unsigned long fretcount;
		unsigned char subceed_check_complete = 0, exceed_check_complete = 0;

		if(!eof_music_paused)
			return 1;	//If the chart is not paused, cancel processing of this processing intensive macro
		if(!eof_read_macro_number(count_string, &fretcount))
			return 1;	//If the number could not be parsed, cancel this processing

		eof_notes_macro_preprocess_rs_fhp_checks_target_fret = fretcount;	//Remember this so IF_ACTIVE_TRACK_RS_ANY_NON_TAP_NOTE_EXCEEDS_FHP_BY_# can tell if it can used the cached result
		eof_notes_macro_note_subceeding_fhp_result = eof_notes_macro_note_exceeding_fhp_result = 2;	//Unless found otherwise, both test results will be presumed false
		eof_notes_macro_note_subceeding_fhp[0] = '\0';	//Erase these strings
		eof_notes_macro_note_exceeding_fhp[0] = '\0';
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(ctr2 = 0; ctr2 < tp->pgnotes; ctr2++)
			{	//For each normal note in the track
				fhp_looked_up = 0;

				//Perform the subceed check if it's incomplete, cache the effective FHP
				if(!subceed_check_complete || (ctr != eof_selected_track))
				{	//If the IF_ACTIVE_TRACK_RS_ANY_NOTE_SUBCEEDS_FHP check isn't completed (or no inactive track has triggered the check conditions)
					lowestfret = eof_pro_guitar_note_lowest_fret(tp, ctr2);	//Find the lowest used fret for the note
					fhp = eof_pro_guitar_track_find_effective_fret_hand_position(tp, tp->pgnote[ctr2]->type, tp->pgnote[ctr2]->pos);	//Find if there's a fret hand position in effect for the note
					fhp_looked_up = 1;

					if(lowestfret && fhp && (lowestfret < fhp))
					{	//If there is a fretted string for this note, and it is below the defined FHP (if any)
						if(ctr != eof_selected_track)
						{	//If this isn't the active track
							eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
							break;	//Stop processing the rest of this track
						}
						eof_notes_panel_print_time(tp->pgnote[ctr2]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
						snprintf(eof_notes_macro_note_subceeding_fhp, sizeof(eof_notes_macro_note_subceeding_fhp) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[ctr2]->type, time_string);	//Write a string identifying the offending note
						subceed_check_complete = 1;
						eof_notes_macro_note_subceeding_fhp_result = 3;	//True
					}
				}

				//Perform the exceed check if it's incomplete
				if(!exceed_check_complete || (ctr != eof_selected_track))
				{	//If the IF_ACTIVE_TRACK_RS_ANY_NON_TAP_NOTE_EXCEEDS_FHP_BY_# check isn't completed (or no inactive track has triggered the check conditions)
					if(!(tp->pgnote[ctr2]->flags & EOF_PRO_GUITAR_NOTE_FLAG_TAP))
					{	//If this isn't a note with tap status
						highestfret = eof_pro_guitar_note_highest_fret(tp, ctr2);	//Find the highest used fret for the note
						if(!fhp_looked_up)
						{	//If the effective FHP wasn't cached from the subceed test
							fhp = eof_pro_guitar_track_find_effective_fret_hand_position(tp, tp->pgnote[ctr2]->type, tp->pgnote[ctr2]->pos);	//Find if there's a fret hand position in effect for the note
						}
						if(highestfret && fhp && (highestfret > fhp + fretcount))
						{	//If there is a fretted string for this note, and it is exceeds the given the defined FHP (if any) by the given amount
							if(ctr != eof_selected_track)
							{	//If this isn't the active track
								eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
								break;	//Stop processing the rest of this track
							}
							eof_notes_panel_print_time(tp->pgnote[ctr2]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
							snprintf(eof_notes_macro_note_exceeding_fhp, sizeof(eof_notes_macro_note_exceeding_fhp) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[ctr2]->type, time_string);	//Write a string identifying the offending note
							exceed_check_complete = 1;
							eof_notes_macro_note_exceeding_fhp_result = 3;	//True
						}
					}
				}

				if((ctr == eof_selected_track) && subceed_check_complete && exceed_check_complete)
					break;	//If both checks were completed for the active track, stop processing the rest of this track
			}
		}

		dest_buffer[0] = '\0';
		return 1;
	}

	//Process the IF_ACTIVE_TRACK_RS_ANY_SLIDES_EXCEED_FRET_#, IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_END_FRET and IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_LINKNEXT macros together in a combined loop to reduce overhead
	count_string = strcasestr_spec(macro, "PREPROCESS_RS_SLIDE_CHECKS_");	//Get a pointer to the text that would be the fret number
	if(count_string)
	{	//If the macro is this string
		unsigned long target_fret;
		unsigned char exceed_check_complete = 0, end_fret_check_complete = 0, linknext_check_complete = 0;

		if(!eof_music_paused)
			return 1;	//If the chart is not paused, cancel processing of this processing intensive macro
		if(!eof_read_macro_number(count_string, &target_fret))
			return 1;	//If the number could not be parsed, cancel this processing

		eof_notes_macro_preprocess_rs_slide_checks_target_fret = target_fret;	//Remember this so IF_ACTIVE_TRACK_RS_ANY_SLIDES_EXCEED_FRET_# can tell if it can used the cached result
		eof_notes_macro_slide_exceeding_fret_result = eof_notes_macro_pitched_slide_missing_end_fret_result = eof_notes_macro_pitched_slide_missing_linknext_result = 2;	//Unless found otherwise, all test results will be presumed false
		eof_notes_macro_slide_exceeding_fret[0] = '\0';			//Erase these strings
		eof_notes_macro_pitched_slide_missing_end_fret[0] = '\0';
		eof_notes_macro_pitched_slide_missing_linknext[0] = '\0';
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
				continue;	//If any Rocksmith errors have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						//Determine techniques used by this note (including applicable technotes using this string), do NOT assume a slide end fret if none is defined
						unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 4, 1);

						//Perform the exceed check if it's incomplete
						if(!exceed_check_complete || (ctr != eof_selected_track))
						{	//If the IF_ACTIVE_TRACK_RS_ANY_SLIDES_EXCEED_FRET_# check isn't completed (or no inactive track has triggered the check conditions)
							if(retflags & (EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_UP | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_DOWN | EOF_PRO_GUITAR_NOTE_FLAG_UNPITCH_SLIDE))
							{	//If the note uses slide technique on this string
								if(((tech.slideto > 0) && (tech.slideto > target_fret)) || ((tech.unpitchedslideto > 0) && (tech.unpitchedslideto > target_fret)))
								{	//If a pitched or unpitched slide goes above the target fret
									if(ctr != eof_selected_track)
									{	//If this isn't the active track
										eof_notes_inactive_track_has_rs_errors = 1;	//Track that an inactive track has a Rocksmith error
										notectr = tp->pgnotes;	//Set a condition to break from note loop
										break;	//Break from string loop
									}
									eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
									snprintf(eof_notes_macro_slide_exceeding_fret, sizeof(eof_notes_macro_slide_exceeding_fret) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
									exceed_check_complete = 1;
									eof_notes_macro_slide_exceeding_fret_result = 3;	//True
								}
							}
						}

						//Perform the end fret check if it's incomplete
						if(!end_fret_check_complete || (ctr != eof_selected_track))
						{	//If the IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_END_FRET check isn't completed (or no inactive track has triggered the check conditions)
							if(retflags & (EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_UP | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_DOWN))
							{	//If the note uses slide technique on this string
								if(tech.slideto < 0)
								{	//If no end of slide position is actually defined
									if(ctr != eof_selected_track)
									{	//If this isn't the active track
										eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
										notectr = tp->pgnotes;	//Set a condition to break from the note loop
										break;	//Break from string loop
									}
									eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
									snprintf(eof_notes_macro_pitched_slide_missing_end_fret, sizeof(eof_notes_macro_pitched_slide_missing_end_fret) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
									end_fret_check_complete = 1;
									eof_notes_macro_pitched_slide_missing_end_fret_result = 3;	//True
								}
							}
						}

						//Perform the linknext check if it's incomplete
						if(!linknext_check_complete || (ctr != eof_selected_track))
						{	//If the IF_ACTIVE_TRACK_RS_ANY_PITCHED_SLIDES_LACK_LINKNEXT check isn't completed (or no inactive track has triggered the check conditions)
							if((tech.slideto > 0) && !tech.linknext)
							{	//If this string of the note slides to a fret, but does not have linknext status
								if(ctr != eof_selected_track)
								{	//If this isn't the active track
									eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
									notectr = tp->pgnotes;	//Set a condition to break from the note loop
									break;	//Break from string loop
								}
								eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
								snprintf(eof_notes_macro_pitched_slide_missing_linknext, sizeof(eof_notes_macro_pitched_slide_missing_linknext) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
								linknext_check_complete = 1;
								eof_notes_macro_pitched_slide_missing_linknext_result = 3;	//True
							}
						}
					}

					if((ctr == eof_selected_track) && exceed_check_complete && end_fret_check_complete && linknext_check_complete)
						break;	//If all checks were completed for the active track, stop processing the rest of the strings for this note
				}//For each string used in this track

				if((ctr == eof_selected_track) && exceed_check_complete && end_fret_check_complete && linknext_check_complete)
					break;	//If all checks were completed for the active track, stop processing the rest of the notes for this track
				if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
					break;	//If any Rocksmith errors have just been found for inactive tracks, and this isn't the active track, stop processing this track
			}//For each normal note in the track
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		dest_buffer[0] = '\0';
		return 1;
	}

	//Process the IF_ACTIVE_TRACK_RS_ANY_BENDS_LACK_STRENGTH_DEFINITION, IF_ACTIVE_TRACK_RS_ANY_OPEN_NOTES_BEND and IF_ACTIVE_TRACK_RS_ANY_TECHNIQUES_MISSING_SUSTAIN macros together in a combined loop to reduce overhead
	if(!ustricmp(macro, "PREPROCESS_RS_OTHER_TECHNIQUE_CHECKS"))
	{
		unsigned char bend_strength_check_complete = 0, open_bend_check_complete = 0, sustain_check_complete = 0;

		eof_notes_macro_bend_missing_strength_result = eof_notes_macro_open_note_bend_result = eof_notes_macro_technique_missing_sustain_result = 2;	//Unless found otherwise, all test results will be presumed false
		eof_notes_macro_bend_missing_strength[0] = '\0';	//Erase these strings
		eof_notes_macro_open_note_bend[0] = '\0';
		eof_notes_macro_technique_missing_sustain[0] = '\0';
		if(!eof_music_paused)
			return 2;	//If the chart is not paused, cancel processing of this processing intensive macro
		for(ctr = 1; ctr < eof_song->tracks; ctr++)
		{	//For each track in the project
			if(!eof_track_is_pro_guitar_track(eof_song, ctr))
				continue;	//Skip non pro guitar tracks
			if(eof_notes_inactive_track_has_rs_warnings && (ctr != eof_selected_track))
				continue;	//If any Rocksmith warnings have already been found for inactive tracks, and this isn't the active track, skip processing it

			restore_tech_view = eof_menu_track_get_tech_view_state(eof_song, ctr);
			eof_menu_track_set_tech_view_state(eof_song, ctr, 0);	//Disable tech view if applicable
			tp = eof_song->pro_guitar_track[eof_song->track[ctr]->tracknum];	//Simplify
			for(notectr = 0;  notectr < tp->pgnotes; notectr++)
			{	//For each normal note in the track
				for(stringnum = 0, bitmask = 1; stringnum < tp->numstrings; stringnum++, bitmask <<= 1)
				{	//For each string used in this track
					if(tp->pgnote[notectr]->note & bitmask)
					{	//If this string is used by the note
						//Determine techniques used by this note (including applicable technotes using this string)
						unsigned long retflags = eof_get_rs_techniques(eof_song, ctr, notectr, stringnum, &tech, 4, 1);

						//Perform the bend strength check if it's incomplete
						if(!bend_strength_check_complete || (ctr != eof_selected_track))
						{	//If the IF_ACTIVE_TRACK_RS_ANY_BENDS_LACK_STRENGTH_DEFINITION check isn't completed (or no inactive track has triggered the check conditions)
							if(tp->pgnote[notectr]->frets[stringnum])
							{	//If the string is not an open note
								if(retflags & EOF_PRO_GUITAR_NOTE_FLAG_BEND)
								{	//If the note uses bend technique on this string
									if((tech.bend == 0) && (tech.bend_defined == 0))
									{	//If no bend strength is actually defined (allowing for a bend strength of zero having been defined)
										if(ctr != eof_selected_track)
										{	//If this isn't the active track
											eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
											notectr = tp->pgnotes;	//Set a condition to break from note loop
											break;	//Break from string loop
										}
										eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
										snprintf(eof_notes_macro_bend_missing_strength, sizeof(eof_notes_macro_bend_missing_strength) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
										bend_strength_check_complete = 1;
										eof_notes_macro_bend_missing_strength_result = 3;	//True
									}
								}
							}
						}

						//Perform the open bend check if it's incomplete
						if(!open_bend_check_complete || (ctr != eof_selected_track))
						{	//If the IF_ACTIVE_TRACK_RS_ANY_OPEN_NOTES_BEND check isn't completed (or no inactive track has triggered the check conditions)
							if(tp->pgnote[notectr]->frets[stringnum] == 0)
							{	//If the string is an open note
								if(retflags & EOF_PRO_GUITAR_NOTE_FLAG_BEND)
								{	//If the note uses bend technique on this string
									if(ctr != eof_selected_track)
									{	//If this isn't the active track
										eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
										notectr = tp->pgnotes;	//Set a condition to break from note loop
										break;	//Break from string loop
									}
									eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
									snprintf(eof_notes_macro_open_note_bend, sizeof(eof_notes_macro_open_note_bend) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
									open_bend_check_complete = 1;
									eof_notes_macro_open_note_bend_result = 3;	//True
								}
							}
						}

						//Perform the notes with technique missing sustain check if it's incomplete
						if(!sustain_check_complete || (ctr != eof_selected_track))
						{	//If the IF_ACTIVE_TRACK_RS_ANY_TECHNIQUES_MISSING_SUSTAIN check isn't completed (or no inactive track has triggered the check conditions)
							if(retflags & (EOF_PRO_GUITAR_NOTE_FLAG_BEND | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_UP | EOF_PRO_GUITAR_NOTE_FLAG_SLIDE_DOWN | EOF_PRO_GUITAR_NOTE_FLAG_UNPITCH_SLIDE | EOF_PRO_GUITAR_NOTE_FLAG_VIBRATO | EOF_NOTE_FLAG_IS_TREMOLO))
							{	//If this string uses any techniques that require sustain
								if(tech.length < 5)
								{	//If the gem for this string would export without at least 5ms of sustain (any amount of sustain less than 5ms was considered as likely to be mis-read by the game's pitch detection)
									if(ctr != eof_selected_track)
									{	//If this isn't the active track
										eof_notes_inactive_track_has_rs_warnings = 1;	//Track that an inactive track has a Rocksmith warning
										notectr = tp->pgnotes;	//Set a condition to break from note loop
										break;	//Break from string loop
									}
									eof_notes_panel_print_time(tp->pgnote[notectr]->pos, time_string, panel->timeformat);	//Build the timestamp in the current time format
									snprintf(eof_notes_macro_technique_missing_sustain, sizeof(eof_notes_macro_technique_missing_sustain) - 1, "%s - diff %u : pos %s", eof_song->track[ctr]->name, tp->pgnote[notectr]->type, time_string);	//Write a string identifying the offending note
									sustain_check_complete = 1;
									eof_notes_macro_technique_missing_sustain_result = 3;	//True
								}
							}
						}
					}

					if((ctr == eof_selected_track) && bend_strength_check_complete && open_bend_check_complete && sustain_check_complete)
						break;	//If all checks were completed for the active track, stop processing the rest of the strings for this note
				}//For each string used in this track

				if((ctr == eof_selected_track) && bend_strength_check_complete && open_bend_check_complete && sustain_check_complete)
					break;	//If all checks were completed for the active track, stop processing the rest of the notes for this track
				if(eof_notes_inactive_track_has_rs_errors && (ctr != eof_selected_track))
					break;	//If any Rocksmith errors have just been found for inactive tracks, and this isn't the active track, stop processing this track
			}
			eof_menu_track_set_tech_view_state(eof_song, ctr, restore_tech_view);	//Re-enable tech view if applicable
		}

		dest_buffer[0] = '\0';
		return 1;
	}


	///Other macros
	if(!ustricmp(macro, "PRINT_RS_SECTION_COUNT_STRING"))
	{
		if(eof_song)
		{
			for(ctr = 0; ctr < eof_song->beats; ctr++)
			{	//For each beat in the chart
				if(eof_song->beat[ctr]->contained_rs_section_event >= 0)
				{	//If this beat has a Rocksmith section
					count++;	//Update Rocksmith section instance counter
				}
			}
			if(count == 1)
				snprintf(dest_buffer, dest_buffer_size, "1 / 100 sections is defined.");
			else
				snprintf(dest_buffer, dest_buffer_size, "%lu / 100 sections are defined.", count);
		}
		return 1;
	}

	if(!ustricmp(macro, "PRINT_RS_MISSING_FINGERING_COUNT_STRING"))
	{
		unsigned long total = 0;
		count = eof_count_immerrock_chords_missing_fingering(&total);
		if(total == 1)
			snprintf(dest_buffer, dest_buffer_size, "%lu out of %lu chord is missing finger definition", count, total);
		else
			snprintf(dest_buffer, dest_buffer_size, "%lu out of %lu chords are missing finger definition", count, total);
		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_NOTE_OCCURRING_BEFORE_MILLIS"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_occurs_before_millis);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_PITCHED_SLIDE_LACKING_LINKNEXT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_pitched_slide_missing_linknext);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_TONE_CHANGE_STARTING_ON_A_NOTE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_starting_on_tone_change);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_NOTE_SUBCEEDING_FHP"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_subceeding_fhp);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_NON_TAP_NOTE_EXCEEDING_FHP"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_exceeding_fhp);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_PITCHED_SLIDE_LACKING_END_FRET"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_pitched_slide_missing_end_fret);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_BEND_LACKING_STRENGTH_DEFINITION"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_bend_missing_strength);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_OPEN_NOTE_WITH_BEND"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_open_note_bend);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_FHP_EXCEEDING_NUMBER"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_fhp_exceeding_number);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_NOTE_EXCEEDING_FRET"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_exceeding_fret);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_NOTE_EXCEEDING_DIFF"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_exceeding_diff);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_SLIDE_EXCEEDING_FRET"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_slide_exceeding_fret);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_TECHNIQUE_MISSING_SUSTAIN"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_technique_missing_sustain);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_NOTE_NAME_MAJ_CONFLICT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_note_name_maj_conflict);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_FINGER_VIOLATION"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_finger_violations);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_FINGER_VIOLATION_REASON"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_finger_violations_reason);

		return 1;
	}

	if(!ustricmp(macro, "RS_FIRST_TECH_NOTE_LACKING_TARGET"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_tech_note_missing_target);

		return 1;
	}

	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_rs_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_lyric_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long tracksize, ctr, count = 0, totalnotecount = 0;
	char *count_string;
	EOF_VOCAL_TRACK *vp = NULL;
	double percent;
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing Lyric Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	if(eof_selected_beat >= eof_song->beats)
		eof_selected_beat = 0;	//If eof_selected_beat had become invalid, select the first beat
	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	if(eof_vocals_selected)
		vp = eof_song->vocal_track[0];	//If the vocal track is active, cache the pointer to the track data

	//Star power lyric line count
	if(!ustricmp(macro, "SP_LYRIC_LINE_COUNT"))
	{
		unsigned long linecount;

		linecount = eof_get_num_lyric_sections(eof_song, EOF_TRACK_VOCALS);	//Redundantly check that this isn't zero to resolve a false positive in Coverity
		for(ctr = 0; ctr < linecount; ctr++)
		{	//For each lyric line
			EOF_PHRASE_SECTION *ptr = eof_get_lyric_section(eof_song, EOF_TRACK_VOCALS, ctr);

			if(ptr && (ptr->flags & EOF_LYRIC_LINE_FLAG_OVERDRIVE))
			{	//If the lyric line was found and it has overdrive status
				count++;
			}
		}
		if(count && linecount)
		{
			percent = (double)count * 100.0 / linecount;
			snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Selected note/lyric value/tone
	if(!ustricmp(macro, "SELECTED_LYRIC_TONE_NAME"))
	{
		if(eof_vocals_selected && (eof_selection.current < tracksize))
		{
			unsigned char tone = eof_get_note_note(eof_song, eof_selected_track, eof_selection.current);

			if(tone)
			{
				snprintf(dest_buffer, dest_buffer_size, "%s", eof_get_tone_name(tone));
				return 1;
			}
		}
		snprintf(dest_buffer, dest_buffer_size, "None");
		return 1;
	}

	//Display the number of pitched lyrics (and the corresponding percentage that is of all notes) in the active vocal track
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_PITCHED_LYRIC"))
	{
		if(vp)
		{	//If the vocal track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each lyric in the track
					if(eof_lyric_is_pitched(vp, ctr))
					{	//If the lyric has a valid pitch and isn't freestyle
						count++;
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of unpitched lyrics (and the corresponding percentage that is of all notes) in the active vocal track
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_UNPITCHED_LYRIC"))
	{
		if(vp)
		{	//If the vocal track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < vp->lyrics; ctr++)
				{	//For each lyric in the track
					if(vp->lyric[ctr]->note == 0)
					{	//If the lyric has no defined pitch
						count++;
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of vocal percussion lyrics (and the corresponding percentage that is of all notes) in the active vocal track
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_PERCUSSION_LYRIC"))
	{
		if(vp)
		{	//If the vocal track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < vp->lyrics; ctr++)
				{	//For each lyric in the track
					if(vp->lyric[ctr]->note == EOF_LYRIC_PERCUSSION)
					{	//If the lyric is percussion
						count++;
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of freestyle lyrics (and the corresponding percentage that is of all notes) in the active vocal track
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_FREESTYLE_LYRIC"))
	{
		if(vp)
		{	//If the vocal track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			(void) eof_count_selected_and_unselected_notes(&totalnotecount);			//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each lyric in the track
					if(eof_lyric_is_freestyle(vp, ctr) == 1)
					{	//If the lyric has a freestyle marker (# or ^)
						count++;
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of pitch shifts (and the corresponding percentage that is of all notes) in the active vocal track
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_PITCH_SHIFT_LYRIC"))
	{
		if(vp)
		{	//If the vocal track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 1; ctr < vp->lyrics; ctr++)
				{	//For each lyric in the track after the first
					if(vp->lyric[ctr]->text[0] == '+')
					{	//If the lyric's text begins with a + sign
						count++;
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	if(!ustricmp(macro, "PRINT_LYRIC_LINE_COUNT_STRING"))
	{
		if(eof_song)
		{
			if(eof_song->vocal_track[0]->lines == 1)
				snprintf(dest_buffer, dest_buffer_size, "1 lyric line is defined.");
			else
				snprintf(dest_buffer, dest_buffer_size, "%lu lyric lines are defined.", eof_song->vocal_track[0]->lines);
		}
		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_EXTENDING_OUTSIDE_LINE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_extending_outside_line);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_WITH_NON_ASCII"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_with_non_ascii);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_OUTSIDE_LINE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_outside_line);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_LINE_BEGINNING_WITH_LOWERCASE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_line_beginning_with_lowercase);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_LINE_EXCEEDING_LENGTH"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_line_exceeding_length);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_CONTAINING_UNWANTED_PUNCTUATION"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_line_contains_unwanted_punct);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_HARM1_LYRIC_LINE_WITH_OVERDRIVE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_harm1_lyric_line_has_overdrive);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_HARM3_LYRIC_LINE"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_harm3_lyric_line);

		return 1;
	}

	if(!ustricmp(macro, "FIRST_LYRIC_NOT_COVERED_IN_PREV_VOCAL_SET"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%s", eof_notes_macro_lyric_not_covered_in_prev_vocal_set);

		return 1;
	}

	//Display the number of notes (and the corresponding percentage that is of all notes) in the active track difficulty with a specific pitch
	count_string = strcasestr_spec(macro, "COUNT_LYRICS_WITH_PITCH_NUMBER_");	//Get a pointer to the text that would be the pitch
	if(count_string)
	{	//If the macro is this string
		unsigned long pitch;

		if(vp)
		{	//If the vocal track is active
			if(eof_read_macro_number(count_string, &pitch))
			{	//If the pitch number was successfully parsed
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each lyric
					if(eof_get_note_note(eof_song, eof_selected_track, ctr) == pitch)
					{	//If the lyric has the target pitch
						count++;
					}
				}
				snprintf(dest_buffer, dest_buffer_size, "%lu", count);
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_lyric_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_expand_notes_window_count_macro(char *macro, char *dest_buffer, unsigned long dest_buffer_size, EOF_TEXT_PANEL *panel)
{
	unsigned long tracknum, tracksize, ctr, count = 0, totalnotecount = 0;
	char *count_string, *gem_string, *status_string;
	EOF_PRO_GUITAR_TRACK *tp = NULL;
	double percent;
	#ifdef EOF_DEBUG
	static char unhandled = 0;
	#endif

	if(!macro || !dest_buffer || (dest_buffer_size < 1) || !panel)
		return 0;	//Invalid parameters
	if(!eof_song)
		return 0;	//No chart loaded

	if(eof_selected_beat >= eof_song->beats)
		eof_selected_beat = 0;	//If eof_selected_beat had become invalid, select the first beat
	tracknum = eof_song->track[eof_selected_track]->tracknum;
	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	if(eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		tp = eof_song->pro_guitar_track[tracknum];	//If the active track is a pro guitar track, cache the pointer to the track data

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t\tProcessing count Notes macro \"%s\"", macro);
		eof_log(eof_log_string, 3);
	}

	//Track solo count
	if(!ustricmp(macro, "TRACK_SOLO_COUNT"))
	{
		count = eof_get_num_solos(eof_song, eof_selected_track);
		if(count)
		{	//If there are any solos in the active track
			snprintf(dest_buffer, dest_buffer_size, "%lu", count);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Track solo count
	if(!ustricmp(macro, "TRACK_SOLO_NOTE_COUNT"))
	{
		count = eof_count_track_num_notes_with_tflag(EOF_NOTE_TFLAG_SOLO_NOTE);

		if(count)
		{	//If there are any solo notes in the active track
			if(tracksize)
			{	//Redundant check to satisfy Coverity
				percent = (double)count * 100.0 / tracksize;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Number of notes selected
	if(!ustricmp(macro, "SELECTED_NOTE_COUNT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%lu", eof_count_selected_and_unselected_notes(NULL));	//Count the number of selected notes, don't track the count of notes in the active track difficulty

		return 1;
	}

	//Track star power count
	if(!ustricmp(macro, "TRACK_SP_COUNT"))
	{
		count = eof_get_num_star_power_paths(eof_song, eof_selected_track);
		if(count)
		{	//If there are any star power sections in the active track
			snprintf(dest_buffer, dest_buffer_size, "%lu", count);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Track star power note count
	if(!ustricmp(macro, "TRACK_SP_NOTE_COUNT"))
	{
		count = eof_count_track_num_notes_with_flag(EOF_NOTE_FLAG_SP);

		if(count)
		{	//If there are any star power sections in the active track
			if(tracksize)
			{	//Redundant check to satisfy Coverity
				percent = (double)count * 100.0 / tracksize;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Track slider count
	if(!ustricmp(macro, "TRACK_SLIDER_COUNT"))
	{
		count = eof_get_num_sliders(eof_song, eof_selected_track);
		if(count)
		{	//If there are any slider sections in the active track
			snprintf(dest_buffer, dest_buffer_size, "%lu", count);
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Track slider note count
	if(!ustricmp(macro, "TRACK_SLIDER_NOTE_COUNT"))
	{
		count = eof_count_track_num_notes_with_flag(EOF_GUITAR_NOTE_FLAG_IS_SLIDER);

		if(count)
		{	//If there are any slider sections in the active track
			if(tracksize)
			{	//Redundant check to satisfy Coverity
				percent = (double)count * 100.0 / tracksize;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		return 1;
	}

	//Number of notes in active track difficulty
	if(!ustricmp(macro, "TRACK_DIFF_NOTE_COUNT"))
	{
		count = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);
		snprintf(dest_buffer, dest_buffer_size, "%lu", count);
		return 1;
	}

	//Number of notes in the flattened active track difficulty
	if(!ustricmp(macro, "TRACK_FLATTENED_DIFF_NOTE_COUNT"))
	{
		count = eof_get_track_flattened_diff_size(eof_song, eof_selected_track, eof_note_type);
		snprintf(dest_buffer, dest_buffer_size, "%lu", count);
		return 1;
	}

	//The number of beats in the project
	if(!ustricmp(macro, "BEAT_COUNT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "%lu", eof_song->beats - 1);
		return 1;
	}

	//The number of beats in the project
	if(!ustricmp(macro, "MEASURE_COUNT"))
	{
		unsigned long measurecount = eof_get_measure(0, 1);	//Count the number of measures

		if(measurecount)
			snprintf(dest_buffer, dest_buffer_size, "%lu", measurecount);
		else
			snprintf(dest_buffer, dest_buffer_size, "(No TS)");

		return 1;
	}

	//Display the number of notes (and the corresponding percentage that is of all notes) in the active track difficulty with a specific gem count
	count_string = strcasestr_spec(macro, "TRACK_DIFF_NUMBER_NOTES_WITH_GEM_COUNT_");	//Get a pointer to the text that would be the gem count
	if(count_string)
	{	//If the macro is this string
		unsigned long gemcount;

		if(eof_read_macro_number(count_string, &gemcount))
		{	//If the gem count was successfully parsed
			count = eof_count_num_notes_with_gem_count(gemcount);		//Determine how many such notes are in the active track difficulty
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{	//If there's at least one note in the active track difficulty
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
			return 1;
		}
	}

	//Display the number of notes in the active track difficulty with a specific gem combination
	gem_string = strcasestr_spec(macro, "TRACK_DIFF_NOTE_COUNT_INSTANCES_");	//Get a pointer to the text that is expected to be the gem combination
	if(gem_string)
	{
		unsigned char gems, toms, cymbals;

		if(eof_read_macro_gem_designations(gem_string, &gems, &toms, &cymbals))
		{	//If the gem designations were successfully parsed
			count = eof_count_num_notes_with_gem_designation(gems, toms, cymbals);		//Determine how many such notes are in the active track difficulty
			snprintf(dest_buffer, dest_buffer_size, "%lu", count);

			return 1;
		}
	}

	//Display the number of notes (and the corresponding percentage that is of all notes) in the active track difficulty with a specific gem combination
	gem_string = strcasestr_spec(macro, "TRACK_DIFF_NOTE_COUNT_AND_RATIO_INSTANCES_");	//Get a pointer to the text that is expected to be the gem combination
	if(gem_string)
	{
		unsigned char gems, cymbals, toms;

		if(eof_read_macro_gem_designations(gem_string, &gems, &toms, &cymbals))
		{	//If the gem designations were successfully parsed
			count = eof_count_num_notes_with_gem_designation(gems, toms, cymbals);		//Determine how many such notes are in the active track difficulty
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{	//If there's at least one note in the active track difficulty
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}

			return 1;
		}
	}

	//Display the number of open chords (and the corresponding percentage that is of all notes) in the active pro guitar track difficulty
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_OPEN_CHORDS"))
	{
		if(tp)
		{	//If a pro guitar track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tp->notes; ctr++)
				{	//For each note in the pro guitar track
					if((tp->note[ctr]->type == eof_note_type) && eof_pro_guitar_note_is_open_chord(tp, ctr))
						count++;	//Count the number of notes in the active difficulty that are open chords
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of barre chords (and the corresponding percentage that is of all notes) in the active pro guitar track difficulty
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_BARRE_CHORDS"))
	{
		if(tp)
		{	//If a pro guitar track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tp->notes; ctr++)
				{	//For each note in the pro guitar track
					if((tp->note[ctr]->type == eof_note_type) && eof_pro_guitar_note_is_barre_chord(tp, ctr))
						count++;	//Count the number of notes in the active difficulty that are barre chords
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of fully string muted notes/chords (and the corresponding percentage that is of all notes) in the active pro guitar track difficulty
	if(!ustricmp(macro, "TRACK_DIFF_COUNT_AND_RATIO_STRING_MUTES"))
	{
		if(tp)
		{	//If a pro guitar track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each note in the track
					if((eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type) && eof_is_string_muted(eof_song, eof_selected_track, ctr))
						count++;	//Count the number of notes in the active difficulty that are fully string muted
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of notes containing expert+ bass drum (and the corresponding percentage that is of all notes) in the active expert drum difficulty
	if(!ustricmp(macro, "TRACK_DIFF_NOTE_COUNT_AND_RATIO_EXPERT_PLUS_BASS"))
	{
		if((eof_note_type == EOF_NOTE_AMAZING) && (eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR))
		{	//If the expert difficulty in either drum track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each note in the track
					if((eof_get_note_type(eof_song, eof_selected_track, ctr) == EOF_NOTE_AMAZING) && (eof_get_note_note(eof_song, eof_selected_track, ctr) & 1))
					{	//If the note is in the expert difficulty and has a gem on lane 1 (bass drum)
						if(eof_get_note_flags(eof_song, eof_selected_track, ctr) & EOF_DRUM_NOTE_FLAG_DBASS)
						{	//If the note has the expert+ double bass status
							count++;
						}
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "0 (0%%)");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of notes containing cymbal drum notes (and the corresponding percentage that is of all notes) in the active drum difficulty
	if(!ustricmp(macro, "TRACK_DIFF_NOTE_COUNT_AND_RATIO_CYMBALS"))
	{
		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//If a drum track is active
			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each note in the track
					if((eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type) && (eof_note_is_cymbal(eof_song, eof_selected_track, ctr)))
					{	//If the note is in the active difficulty and has a cymbal
						count++;
					}
				}
				percent = (double)count * 100.0 / (double)totalnotecount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "None");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of notes containing mine dance notes (and the corresponding percentage that is of all notes) in the active dance difficulty
	if(!ustricmp(macro, "TRACK_DIFF_NOTE_COUNT_AND_RATIO_MINES"))
	{
		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DANCE_TRACK_BEHAVIOR)
		{	//If a dance track is active
			unsigned long totalgemcount = 0, minegemcount = 0;
			double percent2;

			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each note in the track
					if(eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type)
					{	//If the note is in the active difficulty
						unsigned char minemask = eof_get_note_mine(eof_song, eof_selected_track, ctr);
						unsigned char notemask = eof_get_note_note(eof_song, eof_selected_track, ctr);
						minemask &= notemask;	//Set minemask to reflect only mine gems
						if(minemask)
						{	//If this note has at least one mine gem
							count++;
							minegemcount += eof_note_count_colors_bitmask(minemask);	//Count the number of individual mine gems
						}
						totalgemcount += eof_note_count_colors_bitmask(notemask);	//Count the number of all note gems
					}
				}
			}
			if(totalnotecount && totalgemcount)
			{	//If the number of notes and gems were suitably counted
				percent = (double)count * 100.0 / (double)totalnotecount;
				percent2 = (double)minegemcount * 100.0 / (double)totalgemcount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%), %lu gems (~%lu%%)", count, (unsigned long)(percent + 0.5), minegemcount, (unsigned long)(percent2 + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "None");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of notes containing roll dance notes (and the corresponding percentage that is of all notes) in the active dance difficulty
	if(!ustricmp(macro, "TRACK_DIFF_NOTE_COUNT_AND_RATIO_ROLLS"))
	{
		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DANCE_TRACK_BEHAVIOR)
		{	//If a dance track is active
			unsigned long totalgemcount = 0, rollgemcount = 0;
			double percent2;

			totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
			if(totalnotecount)
			{
				for(ctr = 0; ctr < tracksize; ctr++)
				{	//For each note in the track
					if(eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type)
					{	//If the note is in the active difficulty
						unsigned char rollmask = eof_get_note_roll(eof_song, eof_selected_track, ctr);
						unsigned char notemask = eof_get_note_note(eof_song, eof_selected_track, ctr);
						rollmask &= notemask;	//Set rollmask to reflect only roll gems
						if(rollmask)
						{	//If this note has at least one roll gem
							count++;
							rollgemcount += eof_note_count_colors_bitmask(rollmask);	//Count the number of individual roll gems
						}
						totalgemcount += eof_note_count_colors_bitmask(notemask);	//Count the number of all note gems
					}
				}
			}
			if(totalnotecount && totalgemcount)
			{	//If the number of notes and gems were suitably counted
				percent = (double)count * 100.0 / (double)totalnotecount;
				percent2 = (double)rollgemcount * 100.0 / (double)totalgemcount;
				snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%), %lu gems (~%lu%%)", count, (unsigned long)(percent + 0.5), rollgemcount, (unsigned long)(percent2 + 0.5));	//Round to the nearest percent
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "None");
			}
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of notes containing all of one or more statuses (and the corresponding percentage that is of all notes) in the active track difficulty
	status_string = strcasestr_spec(macro, "TRACK_DIFF_NOTE_COUNT_AND_RATIO_STATUS_");	//Get a pointer to the text that is expected to be the status list
	if(status_string)
	{
		unsigned long flaglist = 0;

		totalnotecount = eof_get_track_diff_size(eof_song, eof_selected_track, eof_note_type);	//Count the number of notes in the active track difficulty
		if(totalnotecount)
		{
			if(tp)
			{	//If a pro guitar track is active
				if(strcasestr_normal(status_string, "UP_STRUM"))
					flaglist |= EOF_PRO_GUITAR_NOTE_FLAG_UP_STRUM;		//Evaluate up strum status
				if(strcasestr_normal(status_string, "MID_STRUM"))
					flaglist |= EOF_PRO_GUITAR_NOTE_FLAG_MID_STRUM;	//Evaluate mid strum status
				if(strcasestr_normal(status_string, "DOWN_STRUM"))
					flaglist |= EOF_PRO_GUITAR_NOTE_FLAG_DOWN_STRUM;	//Evaluate down strum status
			}
			else if(eof_track_is_beatable_mode(eof_song, eof_selected_track))
			{	//If a BEATABLE track is active
				if(strcasestr_normal(status_string, "LSNAP"))
					flaglist |= EOF_BEATABLE_NOTE_FLAG_LSNAP;		//Evaluate left snap status
				if(strcasestr_normal(status_string, "RSNAP"))
					flaglist |= EOF_BEATABLE_NOTE_FLAG_RSNAP;		//Evaluate right snap status
			}

			for(ctr = 0; ctr < tracksize; ctr++)
			{	//For each note in the track
				if((eof_get_note_type(eof_song, eof_selected_track, ctr) == eof_note_type) && (((eof_get_note_flags(eof_song, eof_selected_track, ctr) & flaglist) == flaglist)))
				{	//If the note is in the active difficulty and has all of the specified statuses
					count++;
				}
			}
			percent = (double)count * 100.0 / (double)totalnotecount;
			snprintf(dest_buffer, dest_buffer_size, "%lu (~%lu%%)", count, (unsigned long)(percent + 0.5));	//Round to the nearest percent
		}
		else
		{
			snprintf(dest_buffer, dest_buffer_size, "None");
		}

		return 1;
	}

	//Display the number of notes (and the corresponding percentage that is of all notes) in the active track difficulty with a specific pitch
	if(strcasestr_spec(macro, "TRACK_COUNT_HIGHLIGHTED_NOTES"))
	{
		for(ctr = 0; ctr < tracksize; ctr++)
		{	//For each note in the active track
			if(eof_note_is_highlighted(eof_song, eof_selected_track, ctr))
				count++;	//Count the number of highlighted notes
		}
		snprintf(dest_buffer, dest_buffer_size, "%lu", count);

		return 1;
	}

	if(!ustricmp(macro, "PRINT_RB_SECTION_COUNT_STRING"))
	{
		if(eof_song)
		{
			count = eof_count_rockband_sections();
			if(count == 1)
				snprintf(dest_buffer, dest_buffer_size, "1 section is defined.");
			else
				snprintf(dest_buffer, dest_buffer_size, "%lu sections are defined.", count);
		}
		return 1;
	}

	if(!ustricmp(macro, "PRINT_IR_SECTION_COUNT_STRING"))
	{
		if(eof_song)
		{
			count = eof_count_immerrock_sections();
			if(count == 1)
				snprintf(dest_buffer, dest_buffer_size, "1 section is defined.");
			else
				snprintf(dest_buffer, dest_buffer_size, "%lu sections are defined.", count);
		}
		return 1;
	}

	if(!ustricmp(macro, "PRINT_IR_MISSING_FINGERING_COUNT_STRING"))
	{
		unsigned long total = 0;
		count = eof_count_immerrock_chords_missing_fingering(&total);
		if(total == 1)
			snprintf(dest_buffer, dest_buffer_size, "%lu out of %lu chord is missing finger placement.", count, total);
		else
			snprintf(dest_buffer, dest_buffer_size, "%lu out of %lu chords are missing finger placement.", count, total);
		return 1;
	}

	if(!ustricmp(macro, "PRINT_TRACK_UNSNAPPED_NOTE_COUNT"))
	{
		snprintf(dest_buffer, dest_buffer_size, "This track has %lu non grid snapped note%s", eof_notes_macro_number_non_grid_snapped_notes, eof_notes_macro_number_non_grid_snapped_notes > 1 ? "s" : "");

		return 1;
	}

	if(!ustricmp(macro, "TRACK_DRUM_FILL_COUNT"))
	{
		if(!eof_track_is_drum(eof_song, eof_selected_track))
		{	//If a drum track isn't active
			snprintf(dest_buffer, dest_buffer_size, "None");
		}
		else
		{
			unsigned long coda_pos = eof_song_lookup_first_event_pos(eof_song, "[coda]", 0, 0xFFFF, 0);	//Tracks whether the chart defines a coda, at which point a drum fill would be interpreted as a big rock ending instead

			for(ctr = 0; ctr < eof_get_track_size(eof_song, eof_selected_track); ctr++)
			{	//For each note in this drum track
				if(eof_get_note_pos(eof_song, eof_selected_track, ctr) >= coda_pos)
					break;	//If this and all remaining notes are at/after the [coda] event, they are not drum fill markers
				if(eof_get_note_type(eof_song, eof_selected_track, ctr) == EOF_NOTE_SPECIAL)
					count++;	//If this note is in the BRE tab, increment the counter
			}
			if(count)
			{	//If there are any solos in the active track
				snprintf(dest_buffer, dest_buffer_size, "%lu", count);
			}
			else
			{
				snprintf(dest_buffer, dest_buffer_size, "None");
			}
		}
		return 1;
	}

	#ifdef EOF_DEBUG
	if(!unhandled)
	{
		allegro_message("Unhandled macro \"%s\" in eof_expand_notes_window_count_macro()", macro);
		unhandled = 1;
	}
	#endif

	return 0;	//Macro not supported
}

int eof_read_macro_color(char *string, int *color)
{
	if(!string || !color)
		return 0;	//Invalid parameters

	if(!ustricmp(string, "BLACK"))
		*color = eof_color_black;
	else if(!ustricmp(string, "WHITE"))
		*color = eof_color_white;
	else if(!ustricmp(string, "GRAY"))
		*color = eof_color_gray2;
	else if(!ustricmp(string, "RED"))
		*color = eof_color_red;
	else if(!ustricmp(string, "GREEN"))
		*color = eof_color_green;
	else if(!ustricmp(string, "BLUE"))
		*color = eof_color_blue;
	else if(!ustricmp(string, "TURQUOISE"))
		*color = eof_color_turquoise;
	else if(!ustricmp(string, "YELLOW"))
		*color = eof_color_yellow;
	else if(!ustricmp(string, "PURPLE"))
		*color = eof_color_purple;
	else if(!ustricmp(string, "ORANGE"))
		*color = eof_color_orange;
	else if(!ustricmp(string, "SILVER"))
		*color = eof_color_silver;
	else if(!ustricmp(string, "CYAN"))
		*color = eof_color_cyan;
	else if((ustrlen(string) == 6) && eof_string_is_hexadecimal(string))
	{	//If this is a 6 digit hexadecimal string
		int r, g, b;
		char hex[3] = {0};

		hex[0] = string[0];
		hex[1] = string[1];
		r = (int) strtol(hex, NULL, 16);	//Convert these two hex characters into decimal
		hex[0] = string[2];
		hex[1] = string[3];
		g = (int) strtol(hex, NULL, 16);	//Convert these two hex characters into decimal
		hex[0] = string[4];
		hex[1] = string[5];
		b = (int) strtol(hex, NULL, 16);	//Convert these two hex characters into decimal
		*color = makecol(r, g, b);
	}
	else
		return 0;	//Not a valid color

	return 1;
}

int eof_read_macro_number(char *string, unsigned long *number)
{
	unsigned long index, value = 0;
	int ch;

	if(!string || !number)
		return 0;	//Invalid parameters

	for(index = 0; string[index] != '\0'; index++)
	{	//For each character in the string
		ch = string[index];	//Read the character

		if(!isdigit(ch))	//If this isn't a numerical character
			return 0;		//Not a valid number macro

		value *= 10;		//Another digit was read, meaning the previous ones are worth ten times as much
		value += ch - '0';	//Add the numerical conversion of this digit
	}

	if(!index)	//If there were no digits parsed
		return 0;	//Not a valid number macro

	*number = value;
	return 1;		//Return success
}

int eof_read_macro_string(char *string, char *output_string)
{
	unsigned long ctr, index;

	if(!string || !output_string)
		return 0;	//Invalid parameters

	for(ctr = 0, index = 0; string[ctr] != '\0'; ctr++)
	{	//For each character in the input string
		if(string[ctr] == '_')
		{	//Underscore has special treatment
			if(string[ctr + 1] == '_')
			{	//If the next character is also underscore
				output_string[index++] = '_';	//Convert to a single underscore
				ctr++;	//An extra input character was used
			}
			else
			{
				output_string[index++] = ' ';	//Convert to a space character
			}
		}
		else
		{
			output_string[index++] = string[ctr];	//Copy the character as-is
		}
	}
	output_string[index] = '\0';	//Terminate the output string

	return 1;	//Success
}

int eof_read_macro_gem_designations(char *string, unsigned char *bitmask, unsigned char *tomsmask, unsigned char *cymbalsmask)
{
	unsigned long index;
	unsigned char mask = 0, toms = 0, cymbals = 0, oldmask;
	int ch;

	if(!string || !bitmask || !tomsmask || !cymbalsmask)
		return 0;	//Invalid parameters

	for(index = 0; string[index] != '\0'; index++)
	{	//For each character in the string
		ch = string[index];	//Read the character
		oldmask = mask;		//Back up the mask string to determine if the mask was altered in each loop iteration

		if(!isalnum(ch))	//If this isn't an alphabetical or numerical character
			return 0;		//Not a valid gem designation
		if(isalpha(ch))
			ch = toupper(ch);	//Convert letters to uppercase

		//Check for lane number designations
		if(ch == '1')
		{
			mask |= 1;
		}
		else if(ch == '2')
		{
			mask |= 2;
		}
		else if(ch == '3')
		{
			mask |= 4;
		}
		else if(ch == '4')
		{
			mask |= 8;
		}
		else if(ch == '5')
		{
			mask |= 16;
		}
		else if(ch == '6')
		{
			mask |= 32;
		}
		if(mask != oldmask)	//If the mask was updated
			continue;		//Skip the rest of the checks for this character

		//Check for lane color designations
		if(eof_track_is_ghl_mode(eof_song, eof_selected_track))
		{	//GHL tracks have these gem designations:  "B1" = lane 1, "B2" = lane 2, "B3" = lane 3, "W1" = lane 4, "W2" = lane 5, "W3" = lane 6, 'S' = open strum
			if(ch == 'W')
			{	//One of the white gems
				index++;	//Iterate to next character
				ch = string[index];	//Read the character

				if(ch == '1')
				{
					mask |= 8;		//W1 is lane 4
				}
				else if(ch == '2')
				{
					mask |= 16;		//W2 is lane 5
				}
				else if(ch == '3')
				{
					mask |= 32;		//W3 is lane 6
				}
				else
				{
					return 0;	//Invalid gem designation
				}
			}
			else if(ch == 'B')
			{	//One of the black gems
				index++;	//Iterate to next character
				ch = string[index];	//Read the character

				if(ch == '1')
				{
					mask |= 1;		//B1 is lane 1
				}
				else if(ch == '2')
				{
					mask |= 2;		//B2 is lane 2
				}
				else if(ch == '3')
				{
					mask |= 4;		//B3 is lane 3
				}
				else
				{
					return 0;	//Invalid gem designation
				}
			}
			else if(ch == 'S')
			{
				*bitmask = 255;	//Any inclusion of open strum designation will cause it to override any other content in the string
				return 1;		//Return success
			}
		}
		else
		{	//Non GHL tracks have these gem designations:  'G' = lane 1, 'R' = lane 2, 'Y' = lane 3, 'B' = lane 4, 'O' = lane 5, 'P' = lane 6, 'S' = open strum
			//Or:  '1' = lane 1, '2' = lane 2, '3' = lane 3, '4' = lane 4, '5' = lane 5, '6' = lane 6
			if(ch == 'G')
			{
				mask |= 1;
			}
			else if(ch == 'R')
			{
				mask |= 2;
			}
			else if(ch == 'Y')
			{
				mask |= 4;
			}
			else if(ch == 'B')
			{
				mask |= 8;
			}
			else if(ch == 'O')
			{
				mask |= 16;
			}
			else if(ch == 'P')
			{
				mask |= 32;
			}
			else if(ch == 'S')
			{
				*bitmask = 255;	//Any inclusion of open strum designation will cause it to override any other content in the string
				return 1;		//Return success
			}
		}
		if(mask != oldmask)	//If the mask was updated
			continue;		//Skip the rest of the checks for this character

		//Check for drum track specific tom/cymbal designations
		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//Drum tracks have these cymbal and tom designations:  "T3" = lane 3 tom, "T4" = lane 4 tom, "T5" = lane 5 tom, "C3" = lane 3 cymbal, "C4" = lane 4 cymbal, "C5" = lane 5 cymbal
			if(ch == 'T')
			{	//One of the tom gems
				index++;	//Iterate to next character
				ch = string[index];	//Read the character

				if(ch == '3')
				{
					mask |= 4;
					toms |= 4;
				}
				else if(ch == '4')
				{
					mask |= 8;
					toms |= 8;
				}
				else if(ch == '5')
				{
					mask |= 16;
					toms |= 16;
				}
				else
				{
					return 0;	//Invalid gem designation
				}
			}
			else if(ch == 'C')
			{	//One of the cymbal gems
				index++;	//Iterate to next character
				ch = string[index];	//Read the character

				if(ch == '3')
				{
					mask |= 4;
					cymbals |= 4;
				}
				else if(ch == '4')
				{
					mask |= 8;
					cymbals |= 8;
				}
				else if(ch == '5')
				{
					mask |= 16;
					cymbals |= 16;
				}
				else
				{
					return 0;	//Invalid gem designation
				}
			}
		}
	}//For each character in the string

	*bitmask = mask;
	*tomsmask = toms;
	*cymbalsmask = cymbals;
	return 1;	//Return success
}

void eof_render_text_panel(EOF_TEXT_PANEL *panel, int opaque)
{
	char buffer[TEXT_PANEL_BUFFER_SIZE+1], buffer2[TEXT_PANEL_BUFFER_SIZE+1];
	unsigned long src_index, dst_index, linectr = 1;
	int retval;

	if(!eof_song_loaded || !eof_song)	//If a project isn't loaded
		return;			//Return immediately
	if(!panel || !panel->window || !panel->text)	//If the provided panel isn't valid
		return;			//Invalid parameter

	#ifdef EOF_NOTES_COUNT
	eof_string_comparison_count = 0;	//Reset the string comparison counter
	#endif
	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\tRendering text panel for file \"%s\"", panel->filename);
		eof_log(eof_log_string, 3);
	}

	if(!panel->logged)
		eof_log("\t\tClearing window to gray", 3);
	if(opaque && !eof_background)
	{	//If the calling function specified opacity for the info panel and a background image is NOT loaded
		clear_to_color(panel->window->screen, eof_color_fill);
	}

	//Initialize the panel structure
	if(!panel->logged)
		eof_log("\t\tInitializing panel variables", 3);
	panel->ypos = 0;
	panel->xpos = 2;
	panel->color = panel->definedcolor = eof_color_notes_panel_info_fg;
	panel->bgcolor = panel->definedbgcolor = eof_color_notes_panel_info_bg;
	panel->allowempty = 0;
	panel->timeformat = 0;
	panel->flush = 0;
	panel->newline = 0;
	panel->contentprinted = 0;
	panel->symbol = 0;
	panel->endline = 0;
	panel->endpanel = 0;
	panel->last_notice = panel->this_notice = 0;

	//Initialize cached lookup results
	eof_notes_macro_note_subceeding_fhp_result = eof_notes_macro_note_exceeding_fhp_result = 0;
	eof_notes_macro_slide_exceeding_fret_result = eof_notes_macro_pitched_slide_missing_end_fret_result = eof_notes_macro_pitched_slide_missing_linknext_result = 0;

	if((eof_log_level > 2) && !panel->logged)
	{	//If exhaustive logging is enabled and this panel hasn't been logged since it was loaded
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\tBeginning processing of panel text beginning with line:  %.20s", panel->text);
		eof_log(eof_log_string, 3);
	}

	//Parse the contents of the buffered file one line at a time and print each to the screen
	src_index = dst_index = 0;	//Reset these indexes
	eof_notes_inactive_track_has_rs_warnings = eof_notes_inactive_track_has_rs_errors = 0;	//Reset these conditions
	while(panel->text[src_index] != '\0')
	{	//Until the end of the text file is reached
		char thischar = panel->text[src_index++];	//Read one character from the source buffer

		if(dst_index >= TEXT_PANEL_BUFFER_SIZE)
		{	//If the output buffer is full
			buffer[TEXT_PANEL_BUFFER_SIZE] = '\0';	//NULL terminate the buffer at its last byte
			eof_log("\t\t\tBuffer full", 3);
			return;
		}
		if((thischar == '\r') && (panel->text[src_index] == '\n'))
		{	//Carriage return and line feed characters represent a new line
			buffer[dst_index] = '\0';	//NULL terminate the buffer
			retval = eof_expand_notes_window_text(buffer, buffer2, TEXT_PANEL_BUFFER_SIZE, panel);
			if(!retval)
			{	//If the buffer's content was not successfully parsed to expand macros, disable the notes panel
				eof_enable_notes_panel = 0;
				eof_log("\t\t\tMacro expansion error", 3);
				return;
			}
			if(panel->allowempty || panel->contentprinted || (buffer2[0] != '\0'))
			{	//If the printing of an empty line was allowed by the %EMPTY% macro or this line isn't empty
				//If content was printed earlier in the line and flushed to the Notes panel, allow the coordinates to reset to the next line
				if(!panel->logged)
					eof_log("\t\t\tPrinting line", 3);
				textout_ex(panel->window->screen, font, buffer2, panel->xpos, panel->ypos, panel->color, panel->bgcolor);	//Print this line to the screen
				panel->allowempty = 0;		//Reset this condition, it has to be enabled per-line
				panel->xpos = 2;			//Reset the x coordinate to the beginning of the line
				panel->ypos +=12;
				if(panel->this_notice)
					panel->ypos += 3;		//Lower the y coordinate further so that one line of color background doesn't obscure another
				panel->contentprinted = 0;
				if(!panel->logged)
					eof_log("\t\t\tLine printed", 3);
			}

			dst_index = 0;	//Reset the destination buffer index
			src_index++;	//Seek past the line feed character in the source buffer
			if(panel->endpanel)
			{	//If the printing of this panel was signaled to end
				break;	//Break from while loop
			}
			linectr++;		//Track the line number being processed for debugging purposes
			if(!panel->logged)
			{
				(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\tBeginning processing of panel text line #%lu", linectr);
				eof_log(eof_log_string, 3);
			}
			panel->last_notice = panel->this_notice;	//Remember whether the finished line included a color coded notice
			if(panel->xpos > 2)
				panel->this_notice = 0;				//If any content was rendered on the current output line, reset this until a color coded notice is rendered again
			panel->color = panel->definedcolor;		//Re-apply the last explicit text color (to override error/warning/info display macros)
			panel->bgcolor = panel->definedbgcolor;	//Ditto for background color
		}
		else
		{
			buffer[dst_index++] = thischar;	//Append the character to the destination buffer
		}
	}

	//Print any remaining content in the output buffer
	if(dst_index && (dst_index < TEXT_PANEL_BUFFER_SIZE))
	{	//If there are any characters in the destination buffer, and there is room in the buffer for the NULL terminator
		if(!panel->logged)
			eof_log("\t\tProcessing remainder of buffer", 3);
		buffer[dst_index] = '\0';	//NULL terminate the buffer
		retval = eof_expand_notes_window_text(buffer, buffer2, TEXT_PANEL_BUFFER_SIZE, panel);
		if(!retval)
		{	//If the buffer's content was not successfully parsed to expand macros, disable the notes panel
			eof_enable_notes_panel = 0;
			eof_log("\t\t\tMacro expansion error", 3);
			return;
		}
		if((retval == 2) || (buffer2[0] != '\0'))
		{	//If the printing of an empty line was allowed by the %EMPTY% macro or this line isn't empty
			if(!panel->logged)
				eof_log("\t\t\tPrinting line", 3);
			textout_ex(panel->window->screen, font, buffer2, panel->xpos, panel->ypos, panel->color, panel->bgcolor);	//Print this line to the screen
			panel->ypos +=12;
			if(!panel->logged)
				eof_log("\t\t\tLine printed", 3);
		}
	}

	//Draw a border around the edge of the notes panel
	if(!panel->logged)
		eof_log("\t\tPrinting completed.  Rendering panel border", 3);
	if(opaque)
	{	//But only if this panel wasn't meant to obscure whatever it's drawn on top of
		rect(panel->window->screen, 0, 0, panel->window->w - 1, panel->window->h - 1, eof_color_dark_silver);
		rect(panel->window->screen, 1, 1, panel->window->w - 2, panel->window->h - 2, eof_color_black);
		hline(panel->window->screen, 1, panel->window->h - 2, panel->window->w - 2, eof_color_white);
		vline(panel->window->screen, panel->window->w - 2, 1, panel->window->h - 2, eof_color_white);
	}

	if(!panel->logged)
	{
		eof_log("\t\tText panel render complete.", 3);
	#ifdef EOF_NOTES_COUNT
		(void) snprintf(eof_log_string, sizeof(eof_log_string) - 1, "\t\t%lu string comparisons performed.", eof_string_comparison_count);
		eof_log(eof_log_string, 3);
	#endif
	}
	panel->logged = 1;	//Prevent repeated logging of this panel file
}

unsigned long eof_count_num_notes_with_gem_count(unsigned long gemcount)
{
	unsigned long ctr, count, notenum;

	if(!eof_song)
		return 0;	//Error

	notenum = eof_get_track_size(eof_song, eof_selected_track);	//Store this count
	for(ctr = 0, count = 0; ctr < notenum; ctr++)
	{	//For each note in the active track
		if(eof_get_note_type(eof_song, eof_selected_track, ctr) != eof_note_type)	//If this note isn't in the active difficulty
			continue;	//Skip it

		if(eof_legacy_guitar_note_is_open(eof_song, eof_selected_track, ctr))
		{	//If this is an open note
			if(!gemcount)	//If the function is meant to count open notes
				count++;
			continue;		//Skip the rest of the processing for this note
		}
		else
		{	//This is not an open note
			if(!gemcount)	//If the function is meant to count open notes
				continue;	//Skip this note
		}

		if(eof_note_count_colors_bitmask(eof_get_note_note(eof_song, eof_selected_track, ctr)) == gemcount)
		{	//If this note has the target number of gems
			count++;
		}
	}

	return count;
}

unsigned long eof_count_num_notes_with_gem_designation(unsigned char gems, unsigned char toms, unsigned char cymbals)
{
	unsigned long ctr, count, notenum;
	int is_open;

	if(!eof_song)
		return 0;	//Error

	notenum = eof_get_track_size(eof_song, eof_selected_track);	//Store this count
	for(ctr = 0, count = 0; ctr < notenum; ctr++)
	{	//For each note in the active track
		is_open = 0;

		if(eof_get_note_type(eof_song, eof_selected_track, ctr) != eof_note_type)	//If this note isn't in the active difficulty
			continue;	//Skip it

		if(eof_track_is_pro_guitar_track(eof_song, eof_selected_track))
		{	//If a pro guitar track is active
			if(eof_pro_guitar_note_highest_fret(eof_song->pro_guitar_track[eof_song->track[eof_selected_track]->tracknum], ctr) == 0)
			{	//If no gems in this note had a fret value defined (open note)
				if(gems == 255)
				{	//If the function is meant to count open notes
					count++;
					continue;		//Skip the rest of the processing for this note
				}
			}
		}
		else if(eof_legacy_guitar_note_is_open(eof_song, eof_selected_track, ctr))
		{	//If this is an open note in a legacy track
			is_open = 1;
		}
		if(is_open)
		{	//If this is an pro guitar open note
			if(gems == 255)	//If the function is meant to count open notes
				count++;
			continue;		//Skip the rest of the processing for this note
		}
		else
		{	//This is not an open note
			if(gems == 255)	//If the function is meant to count open notes
				continue;	//Skip this note
		}

		if(eof_song->track[eof_selected_track]->track_behavior == EOF_DRUM_TRACK_BEHAVIOR)
		{	//If a drum track is active, check if the tom and cymbal criteria are met
			unsigned char thistoms, thiscymbals;

			(void) eof_get_drum_note_masks(eof_song, eof_selected_track, ctr, &thistoms, &thiscymbals);	//Look up the toms and cymbals used by this note
			if(((toms & thistoms) != toms) || ((cymbals & thiscymbals) != cymbals))
			{	//If this note does not have the required toms or cymbals
				continue;	//Skip it
			}
		}

		if(eof_get_note_note(eof_song, eof_selected_track, ctr) == gems)
		{	//If this note has the target bitmask
			count++;
		}
	}

	return count;
}

unsigned long eof_count_track_num_notes_with_flag(unsigned long flags)
{
	unsigned long ctr, count, tracksize;

	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	for(ctr = 0, count = 0; ctr < tracksize; ctr++)
	{	//For each note in the track
		if(eof_get_note_flags(eof_song, eof_selected_track, ctr) & flags)
		{	//If the note has the specified flag(s)
			count++;
		}
	}

	return count;
}

unsigned long eof_count_track_num_notes_with_tflag(unsigned long tflags)
{
	unsigned long ctr, count, tracksize;

	tracksize = eof_get_track_size(eof_song, eof_selected_track);
	for(ctr = 0, count = 0; ctr < tracksize; ctr++)
	{	//For each note in the track
		if(eof_get_note_tflags(eof_song, eof_selected_track, ctr) & tflags)
		{	//If the note has the specified temporary flag(s)
			count++;
		}
	}

	return count;
}

unsigned long eof_notes_panel_count_section_stats(unsigned long sectiontype, unsigned long *minptr, unsigned long *maxptr, unsigned diff)
{
	unsigned long ctr, notectr, notepos, totalcount = 0, thiscount, tracknotecount, *sectioncount = NULL, min = 0, max = 0;
	EOF_PHRASE_SECTION *phrase = NULL;

	if(eof_lookup_track_section_type(eof_song, eof_selected_track, sectiontype, &sectioncount, &phrase))
	{	//If the array of this section type was found
		tracknotecount = eof_get_track_size(eof_song, eof_selected_track);

		notectr = 0;	//Start by examining the first note in the track
		notepos = eof_get_note_pos(eof_song, eof_selected_track, notectr);

		for(ctr = 0; ctr < *sectioncount; ctr++)
		{	//For each section of this type in the track
			EOF_PHRASE_SECTION *ptr = &phrase[ctr];	//Get a pointer to this section instance

			thiscount = 0;	//Reset this counter
			while(notepos <= ptr->end_pos)
			{	//For all notes at/before the end of this section instance
				if((diff == 0xFF) || (eof_get_note_type(eof_song, eof_selected_track, notectr) == diff))
				{	//If the note is within the scope of difficulty parameter
					if(notepos >= ptr->start_pos)
					{	//If the note is within the scope of this section instance's start/stop timing
						thiscount++;	//Count the number of notes in this section instance
						totalcount++;	//Count the number of notes in all instances of this section
					}
				}

				//Iterate to next note
				notectr++;
				if(notectr >= tracknotecount)
				{	//If all notes in the track have been examined
					break;	//Exit while loop
				}
				notepos = eof_get_note_pos(eof_song, eof_selected_track, notectr);
			}

			if(!min || (thiscount < min))
			{	//If this section has the least number of notes among all examined so far
				min = thiscount;
			}
			if(!max || (thiscount > max))
			{	//If this section has the most notes among all examined so far
				max = thiscount;
			}

			//Iterate to next note
			notectr++;
			if(notectr >= tracknotecount)
			{	//If all notes in the track have been examined
				break;	//Exit for loop
			}
			notepos = eof_get_note_pos(eof_song, eof_selected_track, notectr);
		}
	}

	//Return min and max values by reference if applicable
	if(minptr)
		*minptr = min;
	if(maxptr)
		*maxptr = max;

	return totalcount;
}

void eof_notes_panel_print_time(unsigned long time, char *dest_buffer, int timeformat)
{
	if(!dest_buffer)
		return;

	if(!timeformat)
	{	//Display simply in milliseconds
		snprintf(dest_buffer, 10, "%lums", time);
	}
	else
	{	//Display in mm:ss.ms
		eof_build_mmssms_string(time, NULL, NULL, NULL, dest_buffer);
	}
}
