-- IP-derived location of each Reel play. The IP address itself is never stored.
-- Run once in the Supabase SQL editor before deploying the matching API.

CREATE TABLE IF NOT EXISTS public.reel_play_events (
    id BIGSERIAL PRIMARY KEY,
    reel_id INTEGER NOT NULL REFERENCES public.reels(id) ON DELETE CASCADE,
    viewer_id INTEGER NOT NULL REFERENCES public.users(id) ON DELETE CASCADE,
    city VARCHAR(120) NOT NULL DEFAULT '',
    state VARCHAR(120) NOT NULL DEFAULT '',
    country VARCHAR(120) NOT NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);
CREATE INDEX IF NOT EXISTS ix_reel_play_events_reel
    ON public.reel_play_events(reel_id, created_at);
CREATE INDEX IF NOT EXISTS ix_reel_play_events_viewer
    ON public.reel_play_events(viewer_id, reel_id, created_at);

-- Only the API (direct database connection) should read this table.
ALTER TABLE public.reel_play_events ENABLE ROW LEVEL SECURITY;
