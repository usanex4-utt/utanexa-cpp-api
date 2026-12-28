-- Per-Reel audience attribution and self-declared viewer location.
-- Run once in the Supabase SQL editor before deploying the matching app/API code.

ALTER TABLE public.users
    ADD COLUMN IF NOT EXISTS district VARCHAR(100),
    ADD COLUMN IF NOT EXISTS state VARCHAR(100),
    ADD COLUMN IF NOT EXISTS country VARCHAR(100);

-- One location snapshot per viewer per Reel. Repeat plays do not inflate audience reach.
CREATE TABLE IF NOT EXISTS public.reel_view_locations (
    id BIGSERIAL PRIMARY KEY,
    reel_id INTEGER NOT NULL REFERENCES public.reels(id) ON DELETE CASCADE,
    viewer_id INTEGER NOT NULL REFERENCES public.users(id) ON DELETE CASCADE,
    district VARCHAR(100),
    state VARCHAR(100),
    country VARCHAR(100),
    first_viewed_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    CONSTRAINT uq_reel_view_locations_viewer UNIQUE (reel_id, viewer_id)
);
CREATE INDEX IF NOT EXISTS ix_reel_view_locations_reel
    ON public.reel_view_locations(reel_id, first_viewed_at);

-- A profile visit is attributed only when the viewer taps the creator from that Reel.
CREATE TABLE IF NOT EXISTS public.reel_profile_visits (
    id BIGSERIAL PRIMARY KEY,
    reel_id INTEGER NOT NULL REFERENCES public.reels(id) ON DELETE CASCADE,
    viewer_id INTEGER NOT NULL REFERENCES public.users(id) ON DELETE CASCADE,
    creator_id INTEGER NOT NULL REFERENCES public.users(id) ON DELETE CASCADE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    CONSTRAINT uq_reel_profile_visits_viewer UNIQUE (reel_id, viewer_id)
);
CREATE INDEX IF NOT EXISTS ix_reel_profile_visits_creator
    ON public.reel_profile_visits(creator_id, created_at);
