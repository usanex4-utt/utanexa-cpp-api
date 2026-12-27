# Post analytics API setup

## Required Render environment variable
Set `DATABASE_URL` on the `utanexa-cpp-api` Render service to the same private PostgreSQL connection URL used by the existing FastAPI service. Add it as a secret environment variable; never commit the value.

The service uses the existing `user_sessions` table to validate the existing UtaNexa bearer session and restricts analytics reads to the post owner.

## Supabase migration
Before enabling the feature, run `migrations/001_post_views.sql` once in the Supabase SQL Editor. This creates daily unique post-view records. Existing view history is not backfilled.

## Endpoints
- `GET /api/posts/{post_id}/analytics?metric=views&range=all`
- Metrics: `views`, `likes`, `share`, `comments`, `repost`, `save`
- Ranges: `all`, `7`, `30`, `90` (days, bounded by post creation date)
- `POST /api/posts/{post_id}/view` records at most one view per authenticated user/post/day.

The API expects the existing session token in `Authorization: Bearer <token>`. It does not alter the FastAPI service or its routes.
