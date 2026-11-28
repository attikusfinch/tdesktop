use std::ffi::c_void;

use super::{append_container, append_object, borrow, Bytes, RichField, Value, Write};

#[repr(C)]
pub struct RelatedArticle {
    url: Bytes,
    title: Bytes,
    description: Bytes,
    author: Bytes,
    date: Bytes,
    unixtime: Bytes,
    photo_fields: *const RichField,
    photo_field_count: usize,
    webpage_id: u64,
    photo_id: u64,
    has_photo: u8,
    has_date: u8,
}

fn string(bytes: &Bytes) -> Value<'_> {
    Value::String(unsafe { borrow(bytes.data, bytes.size) })
}

fn optional_string(bytes: &Bytes) -> Value<'_> {
    if bytes.data.is_null() {
        Value::Raw(b"")
    } else {
        string(bytes)
    }
}

fn append_article(output: &mut Vec<u8>, depth: usize, article: &RelatedArticle) {
    let webpage_id = article.webpage_id.to_string();
    let photo_id = (article.has_photo != 0).then(|| article.photo_id.to_string());
    let photo_fields = unsafe { borrow(article.photo_fields, article.photo_field_count) };
    let fields: [(&[u8], Value<'_>); 4] = [
        (b"url", string(&article.url)),
        (b"webpage_id", Value::String(webpage_id.as_bytes())),
        (b"title", optional_string(&article.title)),
        (b"description", optional_string(&article.description)),
    ];
    let photo = photo_id
        .as_ref()
        .map(|id| (&b"photo_id"[..], Value::String(id.as_bytes())));
    let dates: [(&[u8], Value<'_>); 2] = [
        (b"published_date", string(&article.date)),
        (b"published_date_unixtime", string(&article.unixtime)),
    ];
    append_object(
        output,
        depth,
        fields
            .into_iter()
            .chain(photo)
            .chain(photo_fields.iter().map(RichField::as_value))
            .chain([(&b"author"[..], optional_string(&article.author))])
            .chain(dates.into_iter().filter(|_| article.has_date != 0)),
    );
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_related_articles(
    articles: *const RelatedArticle,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    if count == 0 {
        write(context, b"[]".as_ptr(), 2);
        return;
    }
    let articles = unsafe { borrow(articles, count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", articles, |output, article| {
        append_article(output, depth + 1, article);
    });
    write(context, output.as_ptr(), output.len());
}
