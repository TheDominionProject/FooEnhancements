# Foobar Enhancements: help foo_youtube play YouTube.
# 1. Ask the visionos client first. foo_youtube passes its own --extractor-args, which
#    replaces any player_client set in yt-dlp.conf, so this is set here instead.
#    Links from the TV client often fail with 403 in foo_youtube.
# 2. For normal videos, drop HLS formats when direct ones exist: foo_youtube's built-in
#    decoder can't read YouTube's newer HLS audio. Live streams keep HLS.
from yt_dlp.extractor.youtube import YoutubeIE

PREFERRED_CLIENTS = ['visionos', 'tv']


class FooEnhYoutubeIE(YoutubeIE, plugin_name='fooenh'):
    def _configuration_arg(self, key, default=None, *args, **kwargs):
        if key == 'player_client' and not kwargs.get('ie_key'):
            chosen = super()._configuration_arg(key, [], *args, **kwargs)
            if not chosen:
                return list(PREFERRED_CLIENTS)
            return chosen
        if default is None:
            return super()._configuration_arg(key, *args, **kwargs)
        return super()._configuration_arg(key, default, *args, **kwargs)

    def _real_extract(self, url):
        info = super()._real_extract(url)
        fmts = info.get('formats') or []
        if not info.get('is_live') and fmts:
            direct = [f for f in fmts if not str(f.get('protocol', '')).startswith('m3u8')]
            if any(f.get('acodec') not in (None, 'none') for f in direct):
                info['formats'] = direct
        return info
