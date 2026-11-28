/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "export/output/export_output_html.h"

#include "export/output/export_output_html_rust.h"

namespace Export::Output {

QByteArray HtmlWriter::GiftOfferText(
		const Data::ActionStarGift &data,
		bool out,
		const QByteArray &otherName,
		const QByteArray &deadline) {
	auto result = QByteArray();
	HtmlRust::tg_export_html_gift_offer({
		.title = data.title,
		.otherName = otherName,
		.deadline = deadline,
		.whole = data.offerPrice.whole(),
		.nano = data.offerPrice.nano(),
		.number = data.num,
		.ton = data.offerPrice.ton(),
		.out = out,
		.outcome = data.offerOutcome,
		.expired = data.offerExpired,
		.accepted = data.offerAccepted,
		.declined = data.offerDeclined,
	}, &result, [](void *context, const char *data, std::size_t size) {
		static_cast<QByteArray*>(context)->append(data, qsizetype(size));
	});
	return result;
}

} // namespace Export::Output
