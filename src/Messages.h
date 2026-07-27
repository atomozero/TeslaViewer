#ifndef TESLA_MESSAGES_H
#define TESLA_MESSAGES_H

enum {
	kMsgPlaybackTick     = 'tick',
	kMsgPlayPause        = 'plpa',
	kMsgSeek             = 'seek',
	kMsgSpeedChanged     = 'sped',
	kMsgEventSelected    = 'esel',
	kMsgClipSelected     = 'csel',
	kMsgOpenFolder       = 'opfo',
	kMsgRescan           = 'resc',
	kMsgGoToAlarm        = 'gtal',
	kMsgExport           = 'expt',
	kMsgVideoClick       = 'vdcl',
	kMsgSnapshot         = 'snap',
	kMsgOpenFolderDialog = 'opdl',
	kMsgOpenCameraMap    = 'ocmp',
	kMsgCameraMapChanged = 'cmch',
	kMsgSearchChanged    = 'srch',
	kMsgDateFilterChanged= 'dtfl',
	kMsgOpenMap          = 'omap',
	kMsgMapClosed        = 'mclo',
	kMsgAbout            = 'abou',
	kMsgExportSave       = 'exsv',	// B_SAVE_REQUESTED from the export panel
	kMsgExportDone       = 'exdn',	// background ffmpeg job finished
	kMsgSearchApply      = 'srap',	// debounced search timer fired
	kMsgPrevEvent        = 'pvev',
	kMsgNextEvent        = 'nxev',
	kMsgToggleLoop       = 'loop',
	kMsgOpenEventFolder  = 'oevf',
	kMsgShortcuts        = 'shct',
	kMsgScanDone         = 'scdn',	// background folder scan finished
	kMsgExportEvent      = 'expe',	// export the whole event as one 4-up MP4
	kMsgDeleteEvent      = 'dele',	// delete the current event folder
	kMsgOpenPrefs        = 'oprf',	// open the preferences window
	kMsgPrefsChanged     = 'prfc'	// preferences were applied
};

#endif
