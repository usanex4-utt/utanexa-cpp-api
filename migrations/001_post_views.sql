-- Run once in the Supabase SQL editor before enabling post-view analytics.
-- One unique view per authenticated account per post per calendar day.
CREATE TABLE IF NOT EXISTS public.post_views (
    id BIGSERIAL PRIMARY KEY,
    post_id BIGINT NOT NULL REFERENCES public.posts(id) ON DELETE CASCADE,
    viewer_id BIGINT NOT NULL REFERENCES public.users(id) ON DELETE CASCADE,
    view_date DATE NOT NULL DEFAULT CURRENT_DATE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    CONSTRAINT uq_post_views_post_viewer_day UNIQUE (post_id, viewer_id, view_date)
);
CREATE INDEX IF NOT EXISTS ix_post_views_post_date ON public.post_views(post_id, view_date);
CREATE INDEX IF NOT EXISTS ix_post_views_viewer_date ON public.post_views(viewer_id, view_date);
