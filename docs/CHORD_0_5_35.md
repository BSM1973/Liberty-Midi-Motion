# Native capture and export candidate
Capture final MIDI output at 480 PPQ. Start and stop are acknowledged on the audio thread, then offline export owns the stopped buffer. Unbalanced notes or capacity overflow reject export. Native save dialog. Physical host and file dialog tests remain open.
