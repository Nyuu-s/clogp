# clogp
C log plotting tool using raylib

# plan

# Build tool
- Use coib as build tool.

# Platform layer
- map_file() and unmap_file() : CreateFileMapping/MapViewOfFile for windows - mmap for linux
- a thread wrapper over win32 threads and pthreads, atomic progress counter and 'done' flag

# Timestamp parser 
- Pattern tokens : %Y %m %d %H %M %S %f %b %s %%
- configurable str format 
- convert dates to microsec + for time only format handle midnight rollover

# Indexer
- Scan for newlines using memchr (handle crlf)
- each line is either an 'event' (has a timestamp) or greyed out (doesnt). line_offset, event_line, timestamp and line_event will have -1 in that case.
- Detect backward timestamps if yes, stable sort the event and log how many moved.
- Compute elapsed_y = timestamp[i] - timestamp[0] and delta_prev[i]
- check performance before moving onto next step

# Single file elpased view
- Map X to the event index and Y to elapsed time.
- Implement view state, zoom(both axis and single axis) / pan on drag
- Draw axes: Event number on X, Time units on Y
- Per pixel column, draw a line from the first to the last event's Y. When there is at most one eventper pixel, draw segments plus dots
- use EnableEventWaiting() so the app stays idle until input (raylib) 

# Log view
- A virtulized pane that draws only the visible rows from memory map, using monospace font
- Draw grey line dim and place them after the line that preceded them in the file. Expand tabs and support horizontal scrolling.
- Rows follow the time-sorted order and mark events that were moved by the sort

# Linked selection, single file
- Clicking a point scrolls the log view to its line and hightlight it, clicking an event line select its point, clicking a grey line does nothing.
- The delta panel shows dt_prev and dt_next for the selected event

# Multiple files (up to 3 displayed) 
- Per file color , format preset, log pane, with panes side by side or stacked
- Loading uses drag and drop or tinyFileFialogs with progress bar to tell when its done indexing
- Hit testing finds the nearset point across all curves (bounded) 
- the delta panel adds pairwise dt_prev dt_next and the gap  in elapsed time.

# Delta view (not pane)
- A toggle to plot Y as dt_prev , sharing X, selection and clicks with the elapsed view
- Use the maximum per pixel column so spikes stays visible when zoomed out 

# Multi selection
- A selection bitset per file. ctrl+click toggles, Shift+click select ranges in the log view, shift+drag box select on the plot.
- Ctrl+c builds a --fileN\n followed by tha file's selected lines execluding greyed lines in sorted order.
- warn above a size cap then send the text with SetClipboardText.

# Configuration
- An editor for format preset shows a live parse preview against the file's first line
- an ini file storing presets, the last preset used for each file path and window layout

# Polish
- Edge case: Empty files, files with no event (no ts) , a format that matches nothing, a file over 4GB , invalid UTF8, very long lines.
- Package as a single binary per Platform

# For later
- Add option to let user rebase origin of the plot to some file offset, a per file line filter, and live tailing of growing files.












 
