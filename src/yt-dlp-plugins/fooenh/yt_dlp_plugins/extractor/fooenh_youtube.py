# Foobar Enhancements: foo_youtube's built-in decoder can't play YouTube's newer HLS
# audio, so for normal videos drop HLS formats when direct (https) ones exist.
# Live streams keep HLS, which is all they have.
from yt_dlp.extractor.youtube import YoutubeIE


class FooEnhYoutubeIE(YoutubeIE, plugin_name='fooenh'):
    def _real_extract(self, url):
        info = super()._real_extract(url)
        fmts = info.get('formats') or []
        if not info.get('is_live') and fmts:
            direct = [f for f in fmts if not str(f.get('protocol', '')).startswith('m3u8')]
            if any(f.get('acodec') not in (None, 'none') for f in direct):
                info['formats'] = direct
        return info
